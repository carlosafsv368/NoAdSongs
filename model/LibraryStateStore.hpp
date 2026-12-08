#pragma once

#include "Song.hpp"
#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>

struct SongOverride {
    std::string filePath;
    std::string title;
    std::string author;
    std::string album;
    std::string coverPath;
    std::string lyrics;
    bool hasTitle = false;
    bool hasAuthor = false;
    bool hasAlbum = false;
    bool hasCover = false;
    bool hasLyrics = false;
};

struct SortPreference {
    int sortField = 0;
    bool descending = false;
};

class LibraryStateStore {
public:
    LibraryStateStore();
    ~LibraryStateStore();

    void load();
    void save() const;

    void setSortPreference(int sortField, bool descending);
    SortPreference getSortPreference() const;

    void markRemoved(const std::string& filePath);
    bool isRemoved(const std::string& filePath) const;

    void setSongOverride(const SongOverride& ov);
    void applyToSong(Song& song) const;

private:
    std::filesystem::path stateFilePath;
    SortPreference sortPref;
    std::unordered_set<std::string> removedPaths;
    std::unordered_map<std::string, SongOverride> overridesByPath;

    static std::filesystem::path resolveStateFilePath();
    static std::string encodeText(const std::string& s);
    static std::string decodeText(const std::string& s);
};