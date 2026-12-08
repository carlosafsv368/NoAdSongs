#include "LibraryLoader.hpp"
#include <QDirIterator>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <cctype>
#include <string>
#include <unordered_set>
#include <vector>

namespace {
const std::unordered_set<std::string>& getSupportedSet() {
    static const std::unordered_set<std::string> kExts = {
        ".mp3", ".wav", ".flac", ".ogg", ".m4a", ".aac"
    };
    return kExts;
}
} // namespace

LibraryLoader::LibraryLoader() {
    supportedExtensions = {".mp3", ".wav", ".flac", ".ogg", ".m4a", ".aac"};
    metadataCache.load();
}

std::string LibraryLoader::normalizeExtension(const std::filesystem::path& path) const {
    if (!path.has_extension()) {
        return "";
    }

    std::string ext = path.extension().string();
    for (char& c : ext) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return ext;
}

bool LibraryLoader::isSupportedExtension(const std::string& ext) const {
    return getSupportedSet().find(ext) != getSupportedSet().end();
}

bool LibraryLoader::isAudioFile(const std::filesystem::path& filePath) const {
    const std::string ext = normalizeExtension(filePath);
    if (ext.empty()) {
        return false;
    }
    return isSupportedExtension(ext);
}

Song LibraryLoader::createSongFromFile(const std::filesystem::path& filePath) const {
    Song song;
    song.setFilePath(filePath);

    if (metadataCache.tryApply(song, filePath)) {
        return song;
    }

    metadataResolver.resolve(song, filePath);
    metadataCache.store(song, filePath);
    return song;
}

std::vector<Song> LibraryLoader::loadSongs(const std::filesystem::path& folderPath) const {
    const std::vector<std::string> files = findAudioFilesInFolder(folderPath);
    return loadSongsFromFiles(files, true);
}

LibraryLoader& LibraryLoader::getInstance() {
    static LibraryLoader instance;
    return instance;
}

std::vector<std::string> LibraryLoader::findAudioFilesAutomatically() const {
    std::vector<std::string> foundPaths;

    QStringList rootDirs = QStandardPaths::standardLocations(QStandardPaths::MusicLocation);
    rootDirs << QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);

    for (const QString& dirPath : rootDirs) {
        if (dirPath.isEmpty() || !QFileInfo::exists(dirPath)) {
            continue;
        }

        QDirIterator it(
            dirPath,
            QDir::Files | QDir::NoDotAndDotDot,
            QDirIterator::Subdirectories
        );

        while (it.hasNext()) {
            const std::filesystem::path filePath(it.next().toStdString());
            if (isAudioFile(filePath)) {
                foundPaths.push_back(filePath.string());
            }
        }
    }

    return foundPaths;
}

std::vector<std::string> LibraryLoader::findAudioFilesInFolder(const std::filesystem::path& folderPath) const {
    std::vector<std::string> files;
    std::error_code ec;

    if (!std::filesystem::is_directory(folderPath, ec) || ec) {
        return files;
    }

    const auto opts = std::filesystem::directory_options::skip_permission_denied;
    for (std::filesystem::recursive_directory_iterator it(folderPath, opts, ec), end;
         it != end;
         it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        if (it->is_regular_file(ec) && !ec && isAudioFile(it->path())) {
            files.push_back(it->path().string());
        }
        ec.clear();
    }

    return files;
}

std::vector<Song> LibraryLoader::loadSongsFromFiles(const std::vector<std::string>& filePaths, bool saveAfter) const {
    std::vector<Song> foundSongs;
    foundSongs.reserve(filePaths.size());

    std::error_code ec;
    for (const std::string& rawPath : filePaths) {
        const std::filesystem::path filePath(rawPath);
        if (!isAudioFile(filePath)) {
            continue;
        }
        if (!std::filesystem::is_regular_file(filePath, ec) || ec) {
            ec.clear();
            continue;
        }
        foundSongs.push_back(createSongFromFile(filePath));
    }

    if (saveAfter) {
        metadataCache.save();
    }
    return foundSongs;
}

void LibraryLoader::saveCache() const {
    metadataCache.save();
}