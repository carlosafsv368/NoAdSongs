#include "PlaylistManager.hpp"

#include <QDir>
#include <QStandardPaths>
#include <algorithm>
#include <fstream>

PlaylistManager::PlaylistManager() {
    ensureFolderExists();
}

std::filesystem::path PlaylistManager::getPlaylistsFolder() const {
    return playlistsDir;
}

void PlaylistManager::ensureFolderExists() {
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (baseDir.trimmed().isEmpty()) {
        baseDir = QDir::currentPath();
    }
    const QString fullDir = QDir(baseDir).filePath("Playlists");
    playlistsDir = std::filesystem::path(fullDir.toStdWString());

    std::error_code ec;
    std::filesystem::create_directories(playlistsDir, ec);
}

std::string PlaylistManager::sanitizeName(const std::string& name) {
    std::string out;
    out.reserve(name.size());
    for (char c : name) {
        if (c == '/' || c == '\\' || c == ':' || c == '*' ||
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            out.push_back('_');
        } else {
            out.push_back(c);
        }
    }
    while (!out.empty() && (out.front() == ' ' || out.back() == ' ')) {
        if (out.front() == ' ') out.erase(out.begin());
        if (!out.empty() && out.back() == ' ') out.pop_back();
    }
    return out;
}

std::filesystem::path PlaylistManager::fileForName(const std::string& name) const {
    const std::string clean = sanitizeName(name);
    return playlistsDir / (clean + ".playlist");
}

bool PlaylistManager::createPlaylist(const std::string& name) {
    ensureFolderExists();
    const std::string clean = sanitizeName(name);
    if (clean.empty()) {
        return false;
    }
    const std::filesystem::path fp = fileForName(clean);
    std::error_code ec;
    if (std::filesystem::exists(fp, ec)) {
        return true;
    }
    std::ofstream out(fp, std::ios::out | std::ios::trunc);
    return out.is_open();
}

bool PlaylistManager::addTrackToPlaylist(const std::string& playlistName, const std::string& trackPath) {
    ensureFolderExists();
    const std::filesystem::path fp = fileForName(playlistName);
    if (fp.empty() || trackPath.empty()) {
        return false;
    }

    std::vector<std::string> tracks = getPlaylistTracks(playlistName);
    if (std::find(tracks.begin(), tracks.end(), trackPath) == tracks.end()) {
        tracks.push_back(trackPath);
    }

    std::ofstream out(fp, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    for (const std::string& t : tracks) {
        out << t << "\n";
    }
    return true;
}

bool PlaylistManager::removeTrackFromPlaylist(const std::string& playlistName, const std::string& trackPath) {
    const std::filesystem::path fp = fileForName(playlistName);
    std::error_code ec;
    if (!std::filesystem::exists(fp, ec)) {
        return false;
    }

    std::vector<std::string> tracks = getPlaylistTracks(playlistName);
    tracks.erase(std::remove(tracks.begin(), tracks.end(), trackPath), tracks.end());

    std::ofstream out(fp, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    for (const std::string& t : tracks) {
        out << t << "\n";
    }
    return true;
}

std::vector<std::string> PlaylistManager::listPlaylists() const {
    std::vector<std::string> names;
    std::error_code ec;
    if (!std::filesystem::exists(playlistsDir, ec) || !std::filesystem::is_directory(playlistsDir, ec)) {
        return names;
    }

    for (const auto& entry : std::filesystem::directory_iterator(playlistsDir, ec)) {
        if (!entry.is_regular_file(ec)) {
            continue;
        }
        if (entry.path().extension() == ".playlist") {
            names.push_back(entry.path().stem().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::string> PlaylistManager::getPlaylistTracks(const std::string& playlistName) const {
    std::vector<std::string> tracks;
    const std::filesystem::path fp = fileForName(playlistName);
    std::ifstream in(fp, std::ios::in);
    if (!in.is_open()) {
        return tracks;
    }

    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
            line.pop_back();
        }
        if (!line.empty()) {
            tracks.push_back(line);
        }
    }
    return tracks;
}