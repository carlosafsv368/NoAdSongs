#pragma once

#include "Song.hpp"
#include <filesystem>
#include <memory>
#include <vector>

class IMetadataExtractor {
public:
    virtual ~IMetadataExtractor() = default;
    virtual void extract(Song& song, const std::filesystem::path& filePath) const = 0;
};

class FilenameMetadataExtractor final : public IMetadataExtractor {
public:
    void extract(Song& song, const std::filesystem::path& filePath) const override;
};

class FFmpegMetadataExtractor final : public IMetadataExtractor {
public:
    void extract(Song& song, const std::filesystem::path& filePath) const override;
};

class SongMetadataResolver {
private:
    std::vector<std::unique_ptr<IMetadataExtractor>> extractors;

public:
    SongMetadataResolver();
    void addExtractor(std::unique_ptr<IMetadataExtractor> extractor);
    void resolve(Song& song, const std::filesystem::path& filePath) const;
};