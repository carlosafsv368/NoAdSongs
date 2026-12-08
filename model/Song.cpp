#include "Song.hpp"

#include <QMediaPlayer>
#include <QString>
#include <QUrl>
#include <utility>

std::string Song::getAuthor() const {
    return author;
}

std::string Song::getTitle() const {
    return title;
}

std::string Song::getAlbum() const {
    return album;
}

std::string Song::getLyrics() const {
    return lyrics;
}

std::chrono::seconds Song::getDuration() const {
    return duration;
}

std::optional<QImage> Song::getImage() const {
    return image;
}

std::filesystem::path Song::getFilePath() const {
    return filePath;
}

void Song::setAuthor(std::string author) {
    this->author = std::move(author);
}

void Song::setTitle(std::string title) {
    this->title = std::move(title);
}

void Song::setAlbum(std::string album) {
    this->album = std::move(album);
}

void Song::setDuration(std::chrono::seconds duration) {
    this->duration = duration;
}

void Song::setImage(std::optional<QImage> image) {
    this->image = std::move(image);
}

void Song::setFilePath(std::filesystem::path filePath) {
    this->filePath = std::move(filePath);
}

void Song::setLyrics(std::string lyrics) {
    this->lyrics = std::move(lyrics);
}

void Song::play(QMediaPlayer& player) const {
    if (filePath.empty()) {
        return;
    }

    const QString absPath = QString::fromStdString(
        std::filesystem::absolute(filePath).string()
    );
    player.setSource(QUrl::fromLocalFile(absPath));
    player.play();
}