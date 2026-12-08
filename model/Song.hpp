#ifndef SONG_HPP
#define SONG_HPP

#include <QImage>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>

class QMediaPlayer;

class Song {
    private:
        std::string author{"undefined"};
        std::string title{"undefined"};
        std::string album{"undefined"};
        std::string lyrics{"no lyrics avaliable"};
        std::chrono::seconds duration{0};
        std::optional<QImage> image;
        std::filesystem::path filePath;

    public:
        Song() = default;

        std::string getAuthor() const;
        std::string getTitle() const;
        std::string getAlbum() const;
        std::string getLyrics() const;
        std::chrono::seconds getDuration() const;
        std::optional<QImage> getImage() const;
        std::filesystem::path getFilePath() const;

        void setAuthor(std::string author);
        void setTitle(std::string title);
        void setAlbum(std::string album);
        void setDuration(std::chrono::seconds duration);
        void setImage(std::optional<QImage> image);
        void setFilePath(std::filesystem::path filePath);
        void setLyrics(std::string lyrics);

        void play(QMediaPlayer& player) const;
};

#endif // SONG_HPP