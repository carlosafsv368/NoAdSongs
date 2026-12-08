#include "LibraryStateStore.hpp"

#include <QByteArray>
#include <QDir>
#include <QStandardPaths>
#include <fstream>
#include <sstream>

LibraryStateStore::LibraryStateStore() {
    stateFilePath = resolveStateFilePath();
    load();
}

LibraryStateStore::~LibraryStateStore() {
    save();
}

std::filesystem::path LibraryStateStore::resolveStateFilePath() {
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (baseDir.trimmed().isEmpty()) {
        baseDir = QDir::currentPath();
    }
    QDir dir(baseDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return std::filesystem::path(dir.filePath("library_state.tsv").toStdWString());
}

std::string LibraryStateStore::encodeText(const std::string& s) {
    const QByteArray raw(s.data(), static_cast<qsizetype>(s.size()));
    return raw.toBase64().toStdString();
}

std::string LibraryStateStore::decodeText(const std::string& s) {
    const QByteArray decoded = QByteArray::fromBase64(QByteArray::fromStdString(s));
    return std::string(decoded.constData(), static_cast<std::size_t>(decoded.size()));
}

void LibraryStateStore::setSortPreference(int sortField, bool descending) {
    sortPref.sortField = sortField;
    sortPref.descending = descending;
    save();
}

SortPreference LibraryStateStore::getSortPreference() const {
    return sortPref;
}

void LibraryStateStore::markRemoved(const std::string& filePath) {
    const std::string key = std::filesystem::path(filePath).generic_string();
    if (!key.empty()) {
        removedPaths.insert(key);
        overridesByPath.erase(key);
        save();
    }
}

bool LibraryStateStore::isRemoved(const std::string& filePath) const {
    const std::string key = std::filesystem::path(filePath).generic_string();
    return removedPaths.count(key) > 0;
}

void LibraryStateStore::setSongOverride(const SongOverride& ov) {
    const std::string key = std::filesystem::path(ov.filePath).generic_string();
    if (key.empty()) {
        return;
    }
    SongOverride copy = ov;
    copy.filePath = key;
    overridesByPath[key] = copy;
    save();
}

void LibraryStateStore::applyToSong(Song& song) const {
    const std::string key = song.getFilePath().generic_string();
    const auto it = overridesByPath.find(key);
    if (it == overridesByPath.end()) {
        return;
    }
    const SongOverride& ov = it->second;
    if (ov.hasTitle && !ov.title.empty()) {
        song.setTitle(ov.title);
    }
    if (ov.hasAuthor && !ov.author.empty()) {
        song.setAuthor(ov.author);
    }
    if (ov.hasAlbum && !ov.album.empty()) {
        song.setAlbum(ov.album);
    }
    if (ov.hasLyrics) {
        song.setLyrics(ov.lyrics);
    }
}

void LibraryStateStore::save() const {
    std::error_code ec;
    if (stateFilePath.has_parent_path()) {
        std::filesystem::create_directories(stateFilePath.parent_path(), ec);
    }

    std::ofstream out(stateFilePath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return;
    }

    out << "SORT\t" << sortPref.sortField << "\t" << (sortPref.descending ? 1 : 0) << "\n";

    for (const std::string& p : removedPaths) {
        out << "REM\t" << encodeText(p) << "\n";
    }

    for (const auto& [_, ov] : overridesByPath) {
        out << "OVR\t"
            << encodeText(ov.filePath) << "\t"
            << (ov.hasTitle ? 1 : 0) << "\t" << encodeText(ov.title) << "\t"
            << (ov.hasAuthor ? 1 : 0) << "\t" << encodeText(ov.author) << "\t"
            << (ov.hasAlbum ? 1 : 0) << "\t" << encodeText(ov.album) << "\t"
            << (ov.hasCover ? 1 : 0) << "\t" << encodeText(ov.coverPath) << "\t"
            << (ov.hasLyrics ? 1 : 0) << "\t" << encodeText(ov.lyrics) << "\n";
    }
}

void LibraryStateStore::load() {
    removedPaths.clear();
    overridesByPath.clear();
    sortPref = SortPreference{};

    std::ifstream in(stateFilePath, std::ios::in);
    if (!in.is_open()) {
        return;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        std::stringstream ss(line);
        std::string type;
        if (!std::getline(ss, type, '\t')) {
            continue;
        }

        if (type == "SORT") {
            std::string fStr, dStr;
            if (std::getline(ss, fStr, '\t') && std::getline(ss, dStr)) {
                sortPref.sortField = std::stoi(fStr);
                sortPref.descending = (std::stoi(dStr) != 0);
            }
        } else if (type == "REM") {
            std::string pEnc;
            if (std::getline(ss, pEnc)) {
                removedPaths.insert(decodeText(pEnc));
            }
        } else if (type == "OVR") {
            std::string pathEnc, ht, tEnc, ha, aEnc, hal, alEnc, hc, cEnc, hl, lEnc;
            if (std::getline(ss, pathEnc, '\t') &&
                std::getline(ss, ht, '\t') && std::getline(ss, tEnc, '\t') &&
                std::getline(ss, ha, '\t') && std::getline(ss, aEnc, '\t') &&
                std::getline(ss, hal, '\t') && std::getline(ss, alEnc, '\t') &&
                std::getline(ss, hc, '\t') && std::getline(ss, cEnc, '\t') &&
                std::getline(ss, hl, '\t') && std::getline(ss, lEnc)) {
                SongOverride ov;
                ov.filePath = decodeText(pathEnc);
                ov.hasTitle = (std::stoi(ht) != 0);
                ov.title = decodeText(tEnc);
                ov.hasAuthor = (std::stoi(ha) != 0);
                ov.author = decodeText(aEnc);
                ov.hasAlbum = (std::stoi(hal) != 0);
                ov.album = decodeText(alEnc);
                ov.hasCover = (std::stoi(hc) != 0);
                ov.coverPath = decodeText(cEnc);
                ov.hasLyrics = (std::stoi(hl) != 0);
                ov.lyrics = decodeText(lEnc);
                overridesByPath[ov.filePath] = ov;
            }
        }
    }
}