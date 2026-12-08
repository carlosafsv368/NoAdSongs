#include "ListeningStats.hpp"

#include <QDate>
#include <QDir>
#include <QStandardPaths>
#include <algorithm>
#include <fstream>
#include <sstream>

namespace {
constexpr std::int64_t kMaxPlausibleDeltaMs = 1500;
constexpr std::int64_t kAutoSaveThresholdMs = 10000;
}

ListeningStats::ListeningStats() {
    statsFilePath = resolveStatsFilePath();
    load();
}

ListeningStats::~ListeningStats() {
    save();
}

std::filesystem::path ListeningStats::resolveStatsFilePath() {
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (baseDir.trimmed().isEmpty()) {
        baseDir = QDir::currentPath();
    }
    QDir dir(baseDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    const QString fullPath = dir.filePath("listening_stats.tsv");
    return std::filesystem::path(fullPath.toStdWString());
}

std::string ListeningStats::sanitizeField(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c == '\t' || c == '\n' || c == '\r') {
            c = ' ';
        }
    }
    return out;
}

std::string ListeningStats::currentYearMonth() {
    return QDate::currentDate().toString("yyyy-MM").toStdString();
}

std::string ListeningStats::currentYear() {
    return QDate::currentDate().toString("yyyy").toStdString();
}

void ListeningStats::addPlaybackDelta(const Song& song, std::int64_t deltaMs) {
    if (deltaMs <= 0 || deltaMs > kMaxPlausibleDeltaMs) {
        return;
    }

    const std::string ym = currentYearMonth();
    const std::string yr = currentYear();

    monthMsByKey[ym] += deltaMs;
    yearMsByKey[yr] += deltaMs;

    const std::string pathKey = song.getFilePath().generic_string();
    if (!pathKey.empty()) {
        SongPlayEntry& entry = songStatsByPath[pathKey];
        if (entry.filePath.empty()) {
            entry.filePath = pathKey;
        }
        entry.title = song.getTitle();
        entry.author = song.getAuthor();
        entry.msPlayed += deltaMs;
    }

    const std::string author = song.getAuthor();
    if (!author.empty() && author != "undefined") {
        artistMsByName[author] += deltaMs;
    }

    unsavedMs += deltaMs;
    if (unsavedMs >= kAutoSaveThresholdMs) {
        save();
        unsavedMs = 0;
    }
}

void ListeningStats::save() const {
    std::error_code ec;
    if (statsFilePath.has_parent_path()) {
        std::filesystem::create_directories(statsFilePath.parent_path(), ec);
    }

    std::ofstream out(statsFilePath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return;
    }

    for (const auto& [k, v] : monthMsByKey) {
        out << "M\t" << sanitizeField(k) << "\t" << v << "\n";
    }
    for (const auto& [k, v] : yearMsByKey) {
        out << "Y\t" << sanitizeField(k) << "\t" << v << "\n";
    }
    for (const auto& [k, v] : artistMsByName) {
        out << "A\t" << sanitizeField(k) << "\t" << v << "\n";
    }
    for (const auto& [k, v] : songStatsByPath) {
        out << "S\t"
            << sanitizeField(k) << "\t"
            << sanitizeField(v.title) << "\t"
            << sanitizeField(v.author) << "\t"
            << v.msPlayed << "\n";
    }
}

void ListeningStats::load() {
    monthMsByKey.clear();
    yearMsByKey.clear();
    artistMsByName.clear();
    songStatsByPath.clear();
    unsavedMs = 0;

    std::ifstream in(statsFilePath, std::ios::in);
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

        if (type == "M") {
            std::string key, valStr;
            if (std::getline(ss, key, '\t') && std::getline(ss, valStr)) {
                monthMsByKey[key] = std::stoll(valStr);
            }
        } else if (type == "Y") {
            std::string key, valStr;
            if (std::getline(ss, key, '\t') && std::getline(ss, valStr)) {
                yearMsByKey[key] = std::stoll(valStr);
            }
        } else if (type == "A") {
            std::string author, valStr;
            if (std::getline(ss, author, '\t') && std::getline(ss, valStr)) {
                artistMsByName[author] = std::stoll(valStr);
            }
        } else if (type == "S") {
            std::string path, title, author, valStr;
            if (std::getline(ss, path, '\t') &&
                std::getline(ss, title, '\t') &&
                std::getline(ss, author, '\t') &&
                std::getline(ss, valStr)) {
                SongPlayEntry entry;
                entry.filePath = path;
                entry.title = title;
                entry.author = author;
                entry.msPlayed = std::stoll(valStr);
                songStatsByPath[path] = entry;
            }
        }
    }
}

void ListeningStats::reset() {
    monthMsByKey.clear();
    yearMsByKey.clear();
    artistMsByName.clear();
    songStatsByPath.clear();
    unsavedMs = 0;
    save();
}

std::int64_t ListeningStats::getMonthMs(const std::string& yearMonth) const {
    const auto it = monthMsByKey.find(yearMonth);
    return (it != monthMsByKey.end()) ? it->second : 0;
}

std::int64_t ListeningStats::getYearMs(const std::string& year) const {
    const auto it = yearMsByKey.find(year);
    return (it != yearMsByKey.end()) ? it->second : 0;
}

std::int64_t ListeningStats::getCurrentMonthMs() const {
    return getMonthMs(currentYearMonth());
}

std::int64_t ListeningStats::getCurrentYearMs() const {
    return getYearMs(currentYear());
}

std::vector<SongPlayEntry> ListeningStats::getTopSongs(int limit) const {
    std::vector<SongPlayEntry> list;
    list.reserve(songStatsByPath.size());
    for (const auto& [_, entry] : songStatsByPath) {
        if (entry.msPlayed > 0) {
            list.push_back(entry);
        }
    }
    std::sort(list.begin(), list.end(), [](const SongPlayEntry& a, const SongPlayEntry& b) {
        return a.msPlayed > b.msPlayed;
    });
    if (limit > 0 && static_cast<int>(list.size()) > limit) {
        list.resize(static_cast<std::size_t>(limit));
    }
    return list;
}

std::vector<ArtistPlayEntry> ListeningStats::getTopArtists(int limit) const {
    std::vector<ArtistPlayEntry> list;
    list.reserve(artistMsByName.size());
    for (const auto& [author, ms] : artistMsByName) {
        if (ms > 0) {
            list.push_back(ArtistPlayEntry{author, ms});
        }
    }
    std::sort(list.begin(), list.end(), [](const ArtistPlayEntry& a, const ArtistPlayEntry& b) {
        return a.msPlayed > b.msPlayed;
    });
    if (limit > 0 && static_cast<int>(list.size()) > limit) {
        list.resize(static_cast<std::size_t>(limit));
    }
    return list;
}

std::int64_t ListeningStats::getArtistMs(const std::string& author) const {
    const auto it = artistMsByName.find(author);
    return (it != artistMsByName.end()) ? it->second : 0;
}