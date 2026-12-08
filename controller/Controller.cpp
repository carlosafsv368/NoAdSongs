#include "Controller.hpp"

#include <QString>
#include <QUrl>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <random>

Controller::Controller() {
    mediaPlayer = new QMediaPlayer();
    audioOutput = new QAudioOutput();
    audioOutput->setVolume(0.8f);
    mediaPlayer->setAudioOutput(audioOutput);
}

Controller::~Controller() {
    saveAllState();
    if (mediaPlayer) {
        mediaPlayer->stop();
    }
    delete mediaPlayer;
    mediaPlayer = nullptr;
    delete audioOutput;
    audioOutput = nullptr;
}

void Controller::setSongs(const std::vector<Song>& songs) {
    allSongs.clear();
    allSongs.reserve(songs.size());
    for (Song s : songs) {
        if (stateStore.isRemoved(s.getFilePath().generic_string())) {
            continue;
        }
        stateStore.applyToSong(s);
        allSongs.push_back(std::move(s));
    }
}

void Controller::setActivePlaylist(const std::vector<Song>& songs) {
    activePlaylist = songs;
    if (activePlaylist.empty()) {
        currentIndex = -1;
        return;
    }
    if (currentSong.has_value()) {
        currentIndex = -1;
        for (int i = 0; i < static_cast<int>(activePlaylist.size()); ++i) {
            if (activePlaylist[static_cast<std::size_t>(i)].getFilePath() == currentSong->getFilePath()) {
                currentIndex = i;
                break;
            }
        }
    }
}

const std::vector<Song>& Controller::getAllSongs() const {
    return allSongs;
}

int Controller::getSongCount() const {
    return static_cast<int>(allSongs.size());
}

const Song& Controller::getSongAt(int index) const {
    return allSongs.at(static_cast<std::size_t>(index));
}

void Controller::startSongInternal(const Song& song, int idxInActive) {
    currentIndex = idxInActive;
    currentSong = song;
    stateStore.applyToSong(*currentSong);

    if (mediaPlayer) {
        mediaPlayer->stop();
        mediaPlayer->setSource(QUrl());
        const QString qPath = QString::fromStdWString(currentSong->getFilePath().wstring());
        mediaPlayer->setSource(QUrl::fromLocalFile(qPath));
        if (audioOutput) {
            audioOutput->setMuted(false);
        }
        mediaPlayer->play();
    }
}

void Controller::playSong(const Song& song) {
    int idx = -1;
    for (int i = 0; i < static_cast<int>(activePlaylist.size()); ++i) {
        if (activePlaylist[static_cast<std::size_t>(i)].getFilePath() == song.getFilePath()) {
            idx = i;
            break;
        }
    }
    startSongInternal(song, idx);
}

void Controller::playAt(int index) {
    if (index < 0 || index >= static_cast<int>(activePlaylist.size())) {
        return;
    }
    startSongInternal(activePlaylist[static_cast<std::size_t>(index)], index);
}

void Controller::play() {
    if (currentSong.has_value()) {
        if (mediaPlayer) {
            if (mediaPlayer->source().isEmpty()) {
                const QString qPath = QString::fromStdWString(currentSong->getFilePath().wstring());
                mediaPlayer->setSource(QUrl::fromLocalFile(qPath));
            }
            mediaPlayer->play();
        }
        return;
    }
    if (!activePlaylist.empty()) {
        playAt(0);
    }
}

void Controller::pause() {
    if (mediaPlayer) {
        mediaPlayer->pause();
    }
    listeningStats.save();
}

void Controller::next() {
    if (activePlaylist.empty()) {
        return;
    }
    int nextIdx = 0;
    if (shuffleEnabled && activePlaylist.size() > 1) {
        static thread_local std::mt19937 rng{std::random_device{}()};
        std::uniform_int_distribution<int> dist(0, static_cast<int>(activePlaylist.size()) - 1);
        nextIdx = dist(rng);
        if (nextIdx == currentIndex) {
            nextIdx = (currentIndex + 1) % static_cast<int>(activePlaylist.size());
        }
    } else {
        nextIdx = (currentIndex < 0) ? 0 : ((currentIndex + 1) % static_cast<int>(activePlaylist.size()));
    }
    playAt(nextIdx);
}

void Controller::previous() {
    if (activePlaylist.empty()) {
        return;
    }
    int prevIdx = 0;
    if (currentIndex <= 0) {
        prevIdx = static_cast<int>(activePlaylist.size()) - 1;
    } else {
        prevIdx = currentIndex - 1;
    }
    playAt(prevIdx);
}

void Controller::setShuffle(bool enabled) {
    shuffleEnabled = enabled;
}

bool Controller::isShuffle() const {
    return shuffleEnabled;
}

void Controller::changeVolume(float volume) {
    if (audioOutput) {
        audioOutput->setVolume(std::clamp(volume, 0.0f, 1.0f));
    }
}

void Controller::setPositionMs(std::int64_t posMs) {
    if (mediaPlayer) {
        mediaPlayer->setPosition(std::max<std::int64_t>(0, posMs));
    }
}

std::int64_t Controller::getPositionMs() const {
    return mediaPlayer ? mediaPlayer->position() : 0;
}

std::int64_t Controller::getDurationMs() const {
    if (mediaPlayer && mediaPlayer->duration() > 0) {
        return mediaPlayer->duration();
    }
    if (currentSong.has_value()) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(currentSong->getDuration()).count();
    }
    return 0;
}

bool Controller::isPlayingState() const {
    return mediaPlayer && (mediaPlayer->playbackState() == QMediaPlayer::PlayingState);
}

std::optional<Song> Controller::getCurrentSong() const {
    return currentSong;
}

int Controller::getCurrentIndex() const {
    return currentIndex;
}

QMediaPlayer* Controller::getMediaPlayer() const {
    return mediaPlayer;
}

void Controller::addPlaybackDelta(const Song& song, std::int64_t deltaMs) {
    listeningStats.addPlaybackDelta(song, deltaMs);
}

void Controller::saveAllState() {
    listeningStats.save();
    stateStore.save();
}

void Controller::resetListeningStats() {
    listeningStats.reset();
}

std::int64_t Controller::getCurrentMonthMs() const {
    return listeningStats.getCurrentMonthMs();
}

std::int64_t Controller::getCurrentYearMs() const {
    return listeningStats.getCurrentYearMs();
}

std::vector<SongPlayEntry> Controller::getTopSongs(int limit) const {
    return listeningStats.getTopSongs(limit);
}

std::vector<ArtistPlayEntry> Controller::getTopArtists(int limit) const {
    return listeningStats.getTopArtists(limit);
}

bool Controller::createPlaylist(const std::string& name) {
    return playlistManager.createPlaylist(name);
}

bool Controller::addTrackToPlaylist(const std::string& playlistName, const std::string& trackPath) {
    return playlistManager.addTrackToPlaylist(playlistName, trackPath);
}

bool Controller::removeTrackFromPlaylist(const std::string& playlistName, const std::string& trackPath) {
    return playlistManager.removeTrackFromPlaylist(playlistName, trackPath);
}

std::vector<std::string> Controller::listPlaylists() const {
    return playlistManager.listPlaylists();
}

std::vector<std::string> Controller::getPlaylistTracks(const std::string& playlistName) const {
    return playlistManager.getPlaylistTracks(playlistName);
}

SortPreference Controller::getSortPreference() const {
    return stateStore.getSortPreference();
}

void Controller::setSortPreference(int sortField, bool descending) {
    stateStore.setSortPreference(sortField, descending);
}

bool Controller::isSongRemoved(const std::string& filePath) const {
    return stateStore.isRemoved(filePath);
}

void Controller::applyStoredStateToSong(Song& song) const {
    stateStore.applyToSong(song);
}

void Controller::updateSongMetadata(const std::string& filePath,
                                  const std::string& title,
                                  const std::string& author,
                                  const std::string& album,
                                  const std::string& coverPath,
                                  const std::string& lyrics) {
    const std::string key = std::filesystem::path(filePath).generic_string();
    SongOverride ov;
    ov.filePath = key;
    if (!title.empty()) {
        ov.hasTitle = true;
        ov.title = title;
    }
    ov.hasAuthor = true;
    ov.author = author.empty() ? "undefined" : author;
    ov.hasAlbum = true;
    ov.album = album.empty() ? "undefined" : album;
    if (!coverPath.empty()) {
        ov.hasCover = true;
        ov.coverPath = coverPath;
        CoverExtractor::getInstance().setCustomCover(key, coverPath);
    }
    ov.hasLyrics = true;
    ov.lyrics = lyrics;
    stateStore.setSongOverride(ov);

    for (Song& s : allSongs) {
        if (s.getFilePath().generic_string() == key) {
            stateStore.applyToSong(s);
        }
    }
    if (currentSong.has_value() && currentSong->getFilePath().generic_string() == key) {
        stateStore.applyToSong(*currentSong);
    }
}

void Controller::removeSongFromLibrary(const std::string& filePath) {
    const std::string key = std::filesystem::path(filePath).generic_string();
    stateStore.markRemoved(key);
    allSongs.erase(
        std::remove_if(allSongs.begin(), allSongs.end(),
                       [&key](const Song& s) {
                           return s.getFilePath().generic_string() == key;
                       }),
        allSongs.end()
    );
}

QPixmap Controller::getCoverForSong(const Song& song) {
    return CoverExtractor::getInstance().getCoverForFile(song.getFilePath());
}