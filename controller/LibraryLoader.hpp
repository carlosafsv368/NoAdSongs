#pragma once

#include "MetadataCache.hpp"
#include "IMetadataExtractor.hpp"
#include "Song.hpp"
#include <filesystem>
#include <string>
#include <vector>

class LibraryLoader {
private:
    std::vector<std::string> supportedExtensions;
    SongMetadataResolver metadataResolver;
    mutable MetadataCache metadataCache;

    std::string normalizeExtension(const std::filesystem::path& path) const;
    bool isSupportedExtension(const std::string& ext) const;

public:
    LibraryLoader();
    bool isAudioFile(const std::filesystem::path& filePath) const;
    Song createSongFromFile(const std::filesystem::path& filePath) const;
    std::vector<Song> loadSongs(const std::filesystem::path& folderPath) const;
    static LibraryLoader& getInstance();
    std::vector<std::string> findAudioFilesAutomatically() const;
    std::vector<std::string> findAudioFilesInFolder(const std::filesystem::path& folderPath) const;
    std::vector<Song> loadSongsFromFiles(const std::vector<std::string>& filePaths, bool saveAfter = true) const;
    void saveCache() const;
};