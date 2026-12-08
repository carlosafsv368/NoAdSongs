#ifndef PLAYER_HPP
#define PLAYER_HPP

#include "Song.hpp"
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

class QMediaPlayer;
class QAudioOutput;

class Player {
private:
    enum class RepeatMode {
        None,
        All,
        One
    };

    std::unique_ptr<QMediaPlayer> mediaPlayer;
    std::unique_ptr<QAudioOutput> audioOutput;

    std::vector<Song> playlist;
    std::vector<int> playedIndices;
    std::optional<Song> currentSong;
    int currentIndex;
    bool shuffleEnabled;
    bool pendingPlayOnLoad = false;
    RepeatMode repeatMode;

    bool hasBeenPlayed(int index) const;
    void markAsPlayed(int index);
    int pickRandomIndex();
    void startSong(const Song& song);
    Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

public:
    ~Player();

    void setPlaylist(const std::vector<Song>& songs);
    void playSong(const Song& song);
    void playAt(int index);
    void play();
    void pause();
    void stop();
    void next();
    void previous();

    void setShuffle(bool enabled);
    bool isShuffle() const;
    void changeVolume(float volume);

    std::int64_t getPositionMs() const;
    std::int64_t getDurationMs() const;
    void setPositionMs(std::int64_t positionMs);
    bool isPlayingState() const;

    QMediaPlayer* getMediaPlayer() const;

    std::optional<Song> getCurrentSong() const;
    int getCurrentIndex() const;

    static Player& getInstance();
};

#endif