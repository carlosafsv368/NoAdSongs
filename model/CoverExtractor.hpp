#pragma once

#include <QPixmap>
#include <QString>
#include <filesystem>
#include <string>
#include <unordered_map>

class CoverExtractor {
public:
    static CoverExtractor& getInstance();

    void setCustomCover(const std::string& audioFilePath, const std::string& imagePath);
    QPixmap getCoverForFile(const std::filesystem::path& audioFilePath);
    void clearCache();

private:
    CoverExtractor();

    std::unordered_map<std::string, QPixmap> cache;
    std::unordered_map<std::string, std::string> customImagePaths;

    static QPixmap extractEmbeddedCoverFFmpeg(const std::filesystem::path& audioFilePath);
    static QPixmap findFolderCover(const std::filesystem::path& audioFilePath);
};