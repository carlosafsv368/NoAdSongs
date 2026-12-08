#pragma once

#include <filesystem>
#include <string>
#include <vector>

class PlaylistManager {
public:
    PlaylistManager();

    std::filesystem::path getPlaylistsFolder() const;
    bool createPlaylist(const std::string& name);
    bool addTrackToPlaylist(const std::string& playlistName, const std::string& trackPath);
    bool removeTrackFromPlaylist(const std::string& playlistName, const std::string& trackPath);
    std::vector<std::string> listPlaylists() const;
    std::vector<std::string> getPlaylistTracks(const std::string& playlistName) const;

private:
    std::filesystem::path playlistsDir;

    void ensureFolderExists();
    std::filesystem::path fileForName(const std::string& name) const;
    static std::string sanitizeName(const std::string& name);
};