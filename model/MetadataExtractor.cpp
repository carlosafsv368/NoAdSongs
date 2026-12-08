#include "IMetadataExtractor.hpp"
#include <QByteArray>
#include <QImage>
#include <QString>
#include <chrono>
#include <string>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
}

namespace {
constexpr int kCoverThumbSize = 56;

const char* findTagValue(AVFormatContext* fmtCtx, const char* key) {
    if (!fmtCtx) {
        return nullptr;
    }

    if (AVDictionaryEntry* entry = av_dict_get(fmtCtx->metadata, key, nullptr, AV_DICT_IGNORE_SUFFIX)) {
        if (entry->value && *entry->value) {
            return entry->value;
        }
    }

    for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
        AVStream* st = fmtCtx->streams[i];
        if (!st || !st->metadata) {
            continue;
        }
        if (AVDictionaryEntry* entry = av_dict_get(st->metadata, key, nullptr, AV_DICT_IGNORE_SUFFIX)) {
            if (entry->value && *entry->value) {
                return entry->value;
            }
        }
    }

    return nullptr;
}

const char* findLyricsValue(AVFormatContext* fmtCtx) {
    if (!fmtCtx) {
        return nullptr;
    }

    AVDictionaryEntry* entry = nullptr;
    while ((entry = av_dict_get(fmtCtx->metadata, "", entry, AV_DICT_IGNORE_SUFFIX))) {
        if (!entry->key || !entry->value || !*entry->value) {
            continue;
        }
        const QString key = QString::fromUtf8(entry->key).toLower();
        if (key == "lyrics" || key == "unsyncedlyrics" || key.startsWith("lyrics")) {
            return entry->value;
        }
    }

    for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
        AVStream* st = fmtCtx->streams[i];
        if (!st || !st->metadata) {
            continue;
        }
        entry = nullptr;
        while ((entry = av_dict_get(st->metadata, "", entry, AV_DICT_IGNORE_SUFFIX))) {
            if (!entry->key || !entry->value || !*entry->value) {
                continue;
            }
            const QString key = QString::fromUtf8(entry->key).toLower();
            if (key == "lyrics" || key == "unsyncedlyrics" || key.startsWith("lyrics")) {
                return entry->value;
            }
        }
    }

    return nullptr;
}
}

void FilenameMetadataExtractor::extract(Song& song, const std::filesystem::path& filePath) const {
    const std::string stem = filePath.stem().string();
    const std::string delimiter = " - ";
    const size_t pos = stem.find(delimiter);

    if (pos != std::string::npos) {
        const std::string author = stem.substr(0, pos);
        const std::string title = stem.substr(pos + delimiter.size());

        if (!author.empty()) {
            song.setAuthor(author);
        }
        if (!title.empty()) {
            song.setTitle(title);
            return;
        }
    }

    song.setTitle(stem);
}

void FFmpegMetadataExtractor::extract(Song& song, const std::filesystem::path& filePath) const {
    AVFormatContext* fmtCtx = nullptr;
    const std::string pathStr = filePath.string();

    if (avformat_open_input(&fmtCtx, pathStr.c_str(), nullptr, nullptr) < 0) {
        return;
    }

    if (avformat_find_stream_info(fmtCtx, nullptr) >= 0) {
        if (fmtCtx->duration > 0) {
            const auto seconds = static_cast<long long>(fmtCtx->duration / AV_TIME_BASE);
            song.setDuration(std::chrono::seconds{seconds});
        }

        if (const char* artist = findTagValue(fmtCtx, "artist")) {
            song.setAuthor(artist);
        }

        if (const char* album = findTagValue(fmtCtx, "album")) {
            song.setAlbum(album);
        }

        if (const char* title = findTagValue(fmtCtx, "title")) {
            song.setTitle(title);
        }

        if (const char* lyrics = findLyricsValue(fmtCtx)) {
            song.setLyrics(lyrics);
        }

        for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
            AVStream* stream = fmtCtx->streams[i];
            if (stream && (stream->disposition & AV_DISPOSITION_ATTACHED_PIC) && stream->attached_pic.size > 0) {
                const QByteArray bytes = QByteArray::fromRawData(
                    reinterpret_cast<const char*>(stream->attached_pic.data),
                    stream->attached_pic.size
                );
                QImage cover;
                if (cover.loadFromData(bytes) && !cover.isNull()) {
                    song.setImage(cover.scaled(
                        kCoverThumbSize,
                        kCoverThumbSize,
                        Qt::KeepAspectRatioByExpanding,
                        Qt::FastTransformation
                    ));
                    break;
                }
            }
        }
    }

    avformat_close_input(&fmtCtx);
}

SongMetadataResolver::SongMetadataResolver() {
    addExtractor(std::make_unique<FilenameMetadataExtractor>());
    addExtractor(std::make_unique<FFmpegMetadataExtractor>());
}

void SongMetadataResolver::addExtractor(std::unique_ptr<IMetadataExtractor> extractor) {
    if (extractor) {
        extractors.push_back(std::move(extractor));
    }
}

void SongMetadataResolver::resolve(Song& song, const std::filesystem::path& filePath) const {
    for (const auto& extractor : extractors) {
        extractor->extract(song, filePath);
    }
}