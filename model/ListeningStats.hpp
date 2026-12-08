#pragma once

#include "Song.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

struct SongPlayEntry {
    std::string filePath;
    std::string title;
    std::string author;
    std::int64_t msPlayed = 0;
};

struct ArtistPlayEntry {
    std::string author;
    std::int64_t msPlayed = 0;
};

class ListeningStats {
public:
    ListeningStats();
    ~ListeningStats();

    void addPlaybackDelta(const Song& song, std::int64_t deltaMs);
    void save() const;
    void load();
    void reset();

    std::int64_t getMonthMs(const std::string& yearMonth) const;
    std::int64_t getYearMs(const std::string& year) const;
    std::int64_t getCurrentMonthMs() const;
    std::int64_t getCurrentYearMs() const;

    std::vector<SongPlayEntry> getTopSongs(int limit = 5) const;
    std::vector<ArtistPlayEntry> getTopArtists(int limit = 3) const;
    std::int64_t getArtistMs(const std::string& author) const;

    static std::string currentYearMonth();
    static std::string currentYear();

private:
    std::filesystem::path statsFilePath;
    std::unordered_map<std::string, std::int64_t> monthMsByKey;
    std::unordered_map<std::string, std::int64_t> yearMsByKey;
    std::unordered_map<std::string, SongPlayEntry> songStatsByPath;
    std::unordered_map<std::string, std::int64_t> artistMsByName;
    mutable std::int64_t unsavedMs = 0;

    static std::filesystem::path resolveStatsFilePath();
    static std::string sanitizeField(const std::string& s);
};