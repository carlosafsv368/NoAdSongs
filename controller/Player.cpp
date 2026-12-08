#include "Player.hpp"

#include <QAudioOutput>
#include <QDebug>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>

Player::Player()
    : mediaPlayer(std::make_unique<QMediaPlayer>()),
      audioOutput(std::make_unique<QAudioOutput>()),
      currentIndex(-1),
      shuffleEnabled(false),
      pendingPlayOnLoad(false),
      repeatMode(RepeatMode::None) {
    mediaPlayer->setAudioOutput(audioOutput.get());
    audioOutput->setMuted(false);
    audioOutput->setVolume(0.8f);
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    QObject::connect(mediaPlayer.get(), &QMediaPlayer::errorOccurred,
                     [](QMediaPlayer::Error error, const QString& errorString) {
        if (error != QMediaPlayer::NoError) {
            qWarning() << "QMediaPlayer error:" << error << errorString;
        }
    });

    QObject::connect(mediaPlayer.get(), &QMediaPlayer::mediaStatusChanged,
                     [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::InvalidMedia) {
            pendingPlayOnLoad = false;
            return;
        }
        if (pendingPlayOnLoad &&
            (status == QMediaPlayer::LoadedMedia ||
             status == QMediaPlayer::BufferedMedia)) {
            pendingPlayOnLoad = false;
            audioOutput->setMuted(false);
            mediaPlayer->play();
        }
    });
}

Player::~Player() = default;

void Player::setPlaylist(const std::vector<Song>& songs) {
    const std::optional<std::filesystem::path> prevPath =
        currentSong.has_value() ? std::optional<std::filesystem::path>(currentSong->getFilePath()) : std::nullopt;

    playlist = songs;
    playedIndices.clear();

    if (playlist.empty()) {
        currentIndex = -1;
        currentSong = std::nullopt;
        return;
    }

    int matchedIndex = -1;
    if (prevPath.has_value()) {
        for (int i = 0; i < static_cast<int>(playlist.size()); ++i) {
            if (playlist[i].getFilePath() == *prevPath) {
                matchedIndex = i;
                break;
            }
        }
    }

    if (matchedIndex >= 0) {
        currentIndex = matchedIndex;
        currentSong = playlist[currentIndex];
        markAsPlayed(currentIndex);
    } else {
        currentIndex = -1;
        currentSong = std::nullopt;
    }
}

bool Player::hasBeenPlayed(int index) const {
    for (int played : playedIndices) {
        if (played == index) {
            return true;
        }
    }
    return false;
}

void Player::markAsPlayed(int index) {
    if (index < 0 || index >= static_cast<int>(playlist.size())) {
        return;
    }

    if (!hasBeenPlayed(index)) {
        playedIndices.push_back(index);
    }

    if (playedIndices.size() >= playlist.size()) {
        playedIndices.clear();
        playedIndices.push_back(index);
    }
}

int Player::pickRandomIndex() {
    if (playlist.empty()) {
        return -1;
    }
    if (playlist.size() == 1) {
        return 0;
    }

    std::vector<int> candidates;
    for (int i = 0; i < static_cast<int>(playlist.size()); i++) {
        if (!hasBeenPlayed(i) && i != currentIndex) {
            candidates.push_back(i);
        }
    }

    if (candidates.empty()) {
        playedIndices.clear();
        if (currentIndex >= 0) {
            playedIndices.push_back(currentIndex);
        }
        for (int i = 0; i < static_cast<int>(playlist.size()); i++) {
            if (i != currentIndex) {
                candidates.push_back(i);
            }
        }
    }

    if (candidates.empty()) {
        return 0;
    }

    const int randomPos = std::rand() % static_cast<int>(candidates.size());
    return candidates[randomPos];
}

void Player::startSong(const Song& song) {
    currentSong = song;
    const std::filesystem::path fp = song.getFilePath();
    if (fp.empty()) {
        return;
    }

    std::error_code ec;
    const std::filesystem::path absPath = std::filesystem::weakly_canonical(fp, ec);
    const std::filesystem::path finalPath = ec ? std::filesystem::absolute(fp) : absPath;

    const auto u8 = finalPath.u8string();
    const QString qPath = QString::fromUtf8(
        reinterpret_cast<const char*>(u8.data()),
        static_cast<qsizetype>(u8.size())
    );
    const QFileInfo info(qPath);
    if (!info.exists() || !info.isFile()) {
        return;
    }

    pendingPlayOnLoad = true;
    audioOutput->setMuted(false);
    mediaPlayer->setSource(QUrl::fromLocalFile(info.absoluteFilePath()));
    mediaPlayer->play();

    QMediaPlayer* mp = mediaPlayer.get();
    QTimer::singleShot(200, mp, [this, mp]() {
        if (!mp) {
            return;
        }
        if (mp->playbackState() != QMediaPlayer::PlayingState) {
            mp->play();
        }
        if (mp->position() == 0 && mp->duration() > 0) {
            mp->setPosition(1);
            mp->play();
        }
        pendingPlayOnLoad = false;
    });
}

void Player::playSong(const Song& song) {
    for (int i = 0; i < static_cast<int>(playlist.size()); i++) {
        if (playlist[i].getFilePath() == song.getFilePath()) {
            currentIndex = i;
            markAsPlayed(currentIndex);
            break;
        }
    }
    startSong(song);
}

void Player::playAt(int index) {
    if (index < 0 || index >= static_cast<int>(playlist.size())) {
        return;
    }

    currentIndex = index;
    markAsPlayed(currentIndex);
    startSong(playlist[currentIndex]);
}

void Player::play() {
    if (mediaPlayer->playbackState() == QMediaPlayer::PausedState && currentSong.has_value()) {
        pendingPlayOnLoad = false;
        audioOutput->setMuted(false);
        mediaPlayer->play();
        return;
    }

    if (currentIndex >= 0 && currentIndex < static_cast<int>(playlist.size())) {
        playAt(currentIndex);
        return;
    }

    if (currentSong.has_value()) {
        startSong(*currentSong);
    } else if (!playlist.empty()) {
        playAt(0);
    }
}

void Player::pause() {
    pendingPlayOnLoad = false;
    mediaPlayer->pause();
}

void Player::stop() {
    pendingPlayOnLoad = false;
    mediaPlayer->stop();
}

void Player::next() {
    if (playlist.empty()) {
        return;
    }

    if (repeatMode == RepeatMode::One && currentIndex >= 0) {
        playAt(currentIndex);
        return;
    }

    if (shuffleEnabled) {
        playAt(pickRandomIndex());
        return;
    }

    int nextIndex = (currentIndex < 0) ? 0 : (currentIndex + 1);
    if (nextIndex >= static_cast<int>(playlist.size())) {
        if (repeatMode == RepeatMode::All) {
            nextIndex = 0;
        } else {
            stop();
            return;
        }
    }

    playAt(nextIndex);
}

void Player::previous() {
    if (playlist.empty()) {
        return;
    }

    if (shuffleEnabled) {
        playAt(pickRandomIndex());
        return;
    }

    int prevIndex = (currentIndex < 0) ? (static_cast<int>(playlist.size()) - 1) : (currentIndex - 1);
    if (prevIndex < 0) {
        prevIndex = static_cast<int>(playlist.size()) - 1;
    }

    playAt(prevIndex);
}

void Player::setShuffle(bool enabled) {
    shuffleEnabled = enabled;
    if (shuffleEnabled) {
        playedIndices.clear();
        if (currentIndex >= 0) {
            markAsPlayed(currentIndex);
        }
    }
}

bool Player::isShuffle() const {
    return shuffleEnabled;
}

void Player::changeVolume(float volume) {
    const float clamped = std::clamp(volume, 0.0f, 1.0f);
    audioOutput->setVolume(clamped);
}

std::int64_t Player::getPositionMs() const {
    return mediaPlayer ? mediaPlayer->position() : 0;
}

std::int64_t Player::getDurationMs() const {
    return mediaPlayer ? mediaPlayer->duration() : 0;
}

void Player::setPositionMs(std::int64_t positionMs) {
    if (mediaPlayer) {
        mediaPlayer->setPosition(positionMs);
    }
}

bool Player::isPlayingState() const {
    return mediaPlayer && mediaPlayer->playbackState() == QMediaPlayer::PlayingState;
}

QMediaPlayer* Player::getMediaPlayer() const {
    return mediaPlayer.get();
}

std::optional<Song> Player::getCurrentSong() const {
    return currentSong;
}

int Player::getCurrentIndex() const {
    return currentIndex;
}

Player& Player::getInstance() {
    static Player instance;
    return instance;
}