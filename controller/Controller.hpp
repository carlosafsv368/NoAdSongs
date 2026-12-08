#pragma once

#include "CoverExtractor.hpp"
#include "LibraryStateStore.hpp"
#include "ListeningStats.hpp"
#include "PlaylistManager.hpp"
#include "Song.hpp"
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QPixmap>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class Controller {
public:
    Controller();
    ~Controller();

    void setSongs(const std::vector<Song>& songs);
    void setActivePlaylist(const std::vector<Song>& songs);
    const std::vector<Song>& getAllSongs() const;
    int getSongCount() const;
    const Song& getSongAt(int index) const;

    void playSong(const Song& song);
    void playAt(int index);
    void play();
    void pause();
    void next();
    void previous();
    void setShuffle(bool enabled);
    bool isShuffle() const;
    void changeVolume(float volume);
    void setPositionMs(std::int64_t posMs);
    std::int64_t getPositionMs() const;
    std::int64_t getDurationMs() const;
    bool isPlayingState() const;
    std::optional<Song> getCurrentSong() const;
    int getCurrentIndex() const;
    QMediaPlayer* getMediaPlayer() const;

    void addPlaybackDelta(const Song& song, std::int64_t deltaMs);
    void saveAllState();
    void resetListeningStats();
    std::int64_t getCurrentMonthMs() const;
    std::int64_t getCurrentYearMs() const;
    std::vector<SongPlayEntry> getTopSongs(int limit = 5) const;
    std::vector<ArtistPlayEntry> getTopArtists(int limit = 3) const;

    bool createPlaylist(const std::string& name);
    bool addTrackToPlaylist(const std::string& playlistName, const std::string& trackPath);
    bool removeTrackFromPlaylist(const std::string& playlistName, const std::string& trackPath);
    std::vector<std::string> listPlaylists() const;
    std::vector<std::string> getPlaylistTracks(const std::string& playlistName) const;

    SortPreference getSortPreference() const;
    void setSortPreference(int sortField, bool descending);
    bool isSongRemoved(const std::string& filePath) const;
    void applyStoredStateToSong(Song& song) const;
    void updateSongMetadata(const std::string& filePath,
                            const std::string& title,
                            const std::string& author,
                            const std::string& album,
                            const std::string& coverPath,
                            const std::string& lyrics);
    void removeSongFromLibrary(const std::string& filePath);
    QPixmap getCoverForSong(const Song& song);

private:
    std::vector<Song> allSongs;
    std::vector<Song> activePlaylist;
    int currentIndex = -1;
    bool shuffleEnabled = false;
    std::optional<Song> currentSong;

    QAudioOutput* audioOutput = nullptr;
    QMediaPlayer* mediaPlayer = nullptr;

    ListeningStats listeningStats;
    PlaylistManager playlistManager;
    LibraryStateStore stateStore;

    void startSongInternal(const Song& song, int idxInActive);
};