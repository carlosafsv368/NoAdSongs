#include "MetadataCache.hpp"
#include <QImage>
#include <QString>
#include <fstream>
#include <functional>
#include <string>

namespace fs = std::filesystem;

MetadataCache::MetadataCache(const fs::path& cacheFile, const fs::path& coversDir)
    : cacheFilePath(cacheFile), coversDirPath(coversDir) {}

long long MetadataCache::toTicks(const fs::path& filePath) {
    std::error_code ec;
    const auto ftime = fs::last_write_time(filePath, ec);
    if (ec) {
        return 0;
    }
    return ftime.time_since_epoch().count();
}

std::string MetadataCache::sanitize(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == '\t') {
            out += "\\t";
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == '\\') {
            out += "\\\\";
        } else {
            out += c;
        }
    }
    return out;
}

std::string MetadataCache::desanitize(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char next = text[i + 1];
            if (next == 't') {
                out += '\t';
                ++i;
                continue;
            }
            if (next == 'n') {
                out += '\n';
                ++i;
                continue;
            }
            if (next == 'r') {
                out += '\r';
                ++i;
                continue;
            }
            if (next == '\\') {
                out += '\\';
                ++i;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

fs::path MetadataCache::saveCoverImage(const Song& song, const std::string& keyHash) const {
    const auto& coverOpt = song.getImage();
    if (!coverOpt.has_value() || coverOpt->isNull()) {
        return {};
    }

    std::error_code ec;
    fs::create_directories(coversDirPath, ec);

    const QImage thumb = coverOpt->scaled(
        56, 56, Qt::KeepAspectRatioByExpanding, Qt::FastTransformation
    );

    const fs::path outPath = coversDirPath / (keyHash + ".png");
    if (thumb.save(QString::fromStdString(outPath.string()), "PNG")) {
        return outPath;
    }
    return {};
}

void MetadataCache::load() {
    entries.clear();
    std::ifstream in(cacheFilePath);
    if (!in.is_open()) {
        return;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }

        std::string cols[8];
        std::size_t start = 0;
        int colIdx = 0;
        while (colIdx < 8) {
            const std::size_t tabPos = line.find('\t', start);
            if (tabPos == std::string::npos) {
                cols[colIdx] = line.substr(start);
                break;
            }
            cols[colIdx] = line.substr(start, tabPos - start);
            start = tabPos + 1;
            ++colIdx;
        }

        if (colIdx < 6) {
            continue;
        }

        CachedSongEntry entry;
        entry.filePath = desanitize(cols[0]);
        entry.fileSize = std::stoull(cols[1]);
        entry.writeTimeTicks = std::stoll(cols[2]);
        entry.title = desanitize(cols[3]);
        entry.author = desanitize(cols[4]);
        entry.album = desanitize(cols[5]);
        entry.durationSeconds = colIdx >= 6 && !cols[6].empty() ? std::stoll(cols[6]) : 0;
        entry.coverPath = colIdx >= 7 ? desanitize(cols[7]) : "";

        entries[entry.filePath] = entry;
    }
}

bool MetadataCache::tryApply(Song& song, const fs::path& filePath) const {
    const std::string key = filePath.string();
    const auto it = entries.find(key);
    if (it == entries.end()) {
        return false;
    }

    std::error_code ec;
    const auto currentSize = fs::file_size(filePath, ec);
    if (ec) {
        return false;
    }
    const long long currentTicks = toTicks(filePath);

    const CachedSongEntry& entry = it->second;
    if (entry.fileSize != currentSize || entry.writeTimeTicks != currentTicks) {
        return false;
    }

    if (!entry.title.empty()) {
        song.setTitle(entry.title);
    }
    if (!entry.author.empty()) {
        song.setAuthor(entry.author);
    }
    if (!entry.album.empty()) {
        song.setAlbum(entry.album);
    }
    song.setDuration(std::chrono::seconds{entry.durationSeconds});

    return true;
}

void MetadataCache::store(const Song& song, const fs::path& filePath) {
    std::error_code ec;
    const auto currentSize = fs::file_size(filePath, ec);
    if (ec) {
        return;
    }

    const std::string key = filePath.string();
    const std::string hashHex = std::to_string(std::hash<std::string>{}(key));
    const fs::path savedCover = saveCoverImage(song, hashHex);

    CachedSongEntry entry;
    entry.filePath = key;
    entry.fileSize = currentSize;
    entry.writeTimeTicks = toTicks(filePath);
    entry.title = song.getTitle();
    entry.author = song.getAuthor();
    entry.album = song.getAlbum();
    entry.durationSeconds = static_cast<long long>(song.getDuration().count());
    entry.coverPath = savedCover.string();

    entries[key] = entry;
}

void MetadataCache::save() const {
    std::ofstream out(cacheFilePath, std::ios::trunc);
    if (!out.is_open()) {
        return;
    }

    for (const auto& [_, entry] : entries) {
        out << sanitize(entry.filePath) << '\t'
            << entry.fileSize << '\t'
            << entry.writeTimeTicks << '\t'
            << sanitize(entry.title) << '\t'
            << sanitize(entry.author) << '\t'
            << sanitize(entry.album) << '\t'
            << entry.durationSeconds << '\t'
            << sanitize(entry.coverPath) << '\n';
    }
}