#pragma once

#include "Song.hpp"
#include <chrono>
#include <filesystem>
#include <string>
#include <unordered_map>

struct CachedSongEntry {
    std::string filePath;
    std::uintmax_t fileSize = 0;
    long long writeTimeTicks = 0;
    std::string title;
    std::string author;
    std::string album;
    long long durationSeconds = 0;
    std::string coverPath;
};

class MetadataCache {
private:
    std::filesystem::path cacheFilePath;
    std::filesystem::path coversDirPath;
    std::unordered_map<std::string, CachedSongEntry> entries;

    static long long toTicks(const std::filesystem::path& filePath);
    static std::string sanitize(const std::string& text);
    static std::string desanitize(const std::string& text);
    std::filesystem::path saveCoverImage(const Song& song, const std::string& keyHash) const;

public:
    explicit MetadataCache(
        const std::filesystem::path& cacheFile = "metadata_cache.tsv",
        const std::filesystem::path& coversDir = "cache_covers"
    );

    void load();
    bool tryApply(Song& song, const std::filesystem::path& filePath) const;
    void store(const Song& song, const std::filesystem::path& filePath);
    void save() const;
};