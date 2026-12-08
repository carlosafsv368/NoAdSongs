#include "CoverExtractor.hpp"

#include <QImage>
#include <algorithm>
#include <filesystem>
#include <list>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

namespace {
constexpr std::size_t kMaxCachedCovers = 256;
constexpr int kMaxCoverSide = 128;

std::list<std::string>& lruList() {
    static std::list<std::string> list;
    return list;
}

QPixmap normalizeCoverSize(const QPixmap& pm) {
    if (pm.isNull()) {
        return QPixmap();
    }
    if (pm.width() <= kMaxCoverSide && pm.height() <= kMaxCoverSide) {
        return pm;
    }
    return pm.scaled(kMaxCoverSide, kMaxCoverSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}
} // namespace

CoverExtractor::CoverExtractor() = default;

CoverExtractor& CoverExtractor::getInstance() {
    static CoverExtractor instance;
    return instance;
}

void CoverExtractor::setCustomCover(const std::string& audioFilePath, const std::string& imagePath) {
    const std::string key = std::filesystem::path(audioFilePath).generic_string();
    if (key.empty()) {
        return;
    }
    if (imagePath.empty()) {
        customImagePaths.erase(key);
    } else {
        customImagePaths[key] = std::filesystem::path(imagePath).generic_string();
    }
    cache.erase(key);
    lruList().remove(key);
}

void CoverExtractor::clearCache() {
    cache.clear();
    lruList().clear();
}

QPixmap CoverExtractor::findFolderCover(const std::filesystem::path& audioFilePath) {
    if (!audioFilePath.has_parent_path()) {
        return QPixmap();
    }
    const std::filesystem::path dir = audioFilePath.parent_path();
    const char* candidates[] = {"cover.jpg", "cover.jpeg", "cover.png", "folder.jpg", "folder.png"};
    std::error_code ec;
    for (const char* name : candidates) {
        const std::filesystem::path p = dir / name;
        if (std::filesystem::exists(p, ec) && std::filesystem::is_regular_file(p, ec)) {
            QPixmap pm(QString::fromStdWString(p.wstring()));
            if (!pm.isNull()) {
                return normalizeCoverSize(pm);
            }
        }
    }
    return QPixmap();
}

QPixmap CoverExtractor::extractEmbeddedCoverFFmpeg(const std::filesystem::path& audioFilePath) {
    const std::string pathStr = QString::fromStdWString(audioFilePath.wstring()).toStdString();
    AVFormatContext* fmtCtx = nullptr;
    if (avformat_open_input(&fmtCtx, pathStr.c_str(), nullptr, nullptr) < 0 || !fmtCtx) {
        return QPixmap();
    }

    if (avformat_find_stream_info(fmtCtx, nullptr) < 0) {
        avformat_close_input(&fmtCtx);
        return QPixmap();
    }

    int picStreamIdx = -1;
    for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
        AVStream* st = fmtCtx->streams[i];
        if (st && (st->disposition & AV_DISPOSITION_ATTACHED_PIC)) {
            picStreamIdx = static_cast<int>(i);
            break;
        }
    }

    if (picStreamIdx < 0) {
        avformat_close_input(&fmtCtx);
        return QPixmap();
    }

    AVStream* st = fmtCtx->streams[picStreamIdx];
    const AVCodec* codec = avcodec_find_decoder(st->codecpar->codec_id);
    if (!codec) {
        avformat_close_input(&fmtCtx);
        return QPixmap();
    }

    AVCodecContext* decCtx = avcodec_alloc_context3(codec);
    if (!decCtx || avcodec_parameters_to_context(decCtx, st->codecpar) < 0 ||
        avcodec_open2(decCtx, codec, nullptr) < 0) {
        if (decCtx) avcodec_free_context(&decCtx);
        avformat_close_input(&fmtCtx);
        return QPixmap();
    }

    AVPacket* pkt = st->attached_pic.data ? &st->attached_pic : av_packet_alloc();
    bool gotFrame = false;
    AVFrame* frame = av_frame_alloc();

    if (st->attached_pic.data && st->attached_pic.size > 0) {
        if (avcodec_send_packet(decCtx, &st->attached_pic) >= 0 &&
            avcodec_receive_frame(decCtx, frame) >= 0) {
            gotFrame = true;
        }
    } else if (pkt) {
        while (av_read_frame(fmtCtx, pkt) >= 0) {
            if (pkt->stream_index == picStreamIdx) {
                if (avcodec_send_packet(decCtx, pkt) >= 0 &&
                    avcodec_receive_frame(decCtx, frame) >= 0) {
                    gotFrame = true;
                }
                av_packet_unref(pkt);
                break;
            }
            av_packet_unref(pkt);
        }
        av_packet_free(&pkt);
    }

    QPixmap result;
    if (gotFrame && frame->width > 0 && frame->height > 0) {
        const int w = frame->width;
        const int h = frame->height;
        SwsContext* sws = sws_getContext(
            w, h, static_cast<AVPixelFormat>(frame->format),
            w, h, AV_PIX_FMT_RGBA,
            SWS_BILINEAR, nullptr, nullptr, nullptr
        );
        if (sws) {
            QImage img(w, h, QImage::Format_RGBA8888);
            uint8_t* dstData[4] = {img.bits(), nullptr, nullptr, nullptr};
            int dstLinesize[4] = {static_cast<int>(img.bytesPerLine()), 0, 0, 0};
            sws_scale(sws, frame->data, frame->linesize, 0, h, dstData, dstLinesize);
            sws_freeContext(sws);
            result = normalizeCoverSize(QPixmap::fromImage(img.copy()));
        }
    }

    av_frame_free(&frame);
    avcodec_free_context(&decCtx);
    avformat_close_input(&fmtCtx);
    return result;
}

QPixmap CoverExtractor::getCoverForFile(const std::filesystem::path& audioFilePath) {
    if (audioFilePath.empty()) {
        return QPixmap();
    }

    const std::string key = audioFilePath.generic_string();
    auto& lru = lruList();
    const auto cachedIt = cache.find(key);
    if (cachedIt != cache.end()) {
        lru.remove(key);
        lru.push_front(key);
        return cachedIt->second;
    }

    QPixmap pm;
    const auto customIt = customImagePaths.find(key);
    if (customIt != customImagePaths.end() && !customIt->second.empty()) {
        pm.load(QString::fromStdString(customIt->second));
        pm = normalizeCoverSize(pm);
    }

    if (pm.isNull()) {
        pm = extractEmbeddedCoverFFmpeg(audioFilePath);
    }

    if (pm.isNull()) {
        pm = findFolderCover(audioFilePath);
    }

    if (!pm.isNull()) {
        while (cache.size() >= kMaxCachedCovers && !lru.empty()) {
            const std::string oldest = lru.back();
            lru.pop_back();
            cache.erase(oldest);
        }
        cache[key] = pm;
        lru.push_front(key);
    }

    return pm;
}