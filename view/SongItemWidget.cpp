#include "SongItemWidget.hpp"

#include <QColor>
#include <QEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPixmap>
#include <QVBoxLayout>
#include <chrono>

namespace {
const QPixmap& getDefaultCoverPixmap() {
    static QPixmap defaultCover = []() {
        QPixmap pm(56, 56);
        pm.fill(QColor("#2B2B33"));
        return pm;
    }();
    return defaultCover;
}
} // namespace

SongItemWidget::SongItemWidget(int songIndex, const Song& song, QWidget* parent)
    : QWidget(parent)
    , songIndex(songIndex) {
    setupUi();
    applySongData(song);
    setThemeColors("#F3F4F6", "#9CA3AF", "#93C5FD");
}

void SongItemWidget::setupUi() {
    setAttribute(Qt::WA_StyledBackground, true);

    mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(8, 6, 12, 6);
    mainLayout->setSpacing(12);

    coverLabel = new QLabel(this);
    coverLabel->setFixedSize(56, 56);
    coverLabel->setScaledContents(true);
    coverLabel->setPixmap(getDefaultCoverPixmap());
    mainLayout->addWidget(coverLabel);

    infoLayout = new QVBoxLayout();
    infoLayout->setContentsMargins(0, 2, 0, 2);
    infoLayout->setSpacing(3);

    titleLabel = new QLabel(this);
    titleLabel->setObjectName("songTitleLabel");

    metaLayout = new QHBoxLayout();
    metaLayout->setContentsMargins(0, 0, 0, 0);
    metaLayout->setSpacing(10);

    authorLabel = new QLabel(this);
    authorLabel->setObjectName("songMetaLabel");

    albumLabel = new QLabel(this);
    albumLabel->setObjectName("songMetaLabel");

    lyricsLinkLabel = new QLabel("Lyrics >", this);
    lyricsLinkLabel->setObjectName("songLyricsLabel");
    lyricsLinkLabel->setCursor(Qt::PointingHandCursor);
    lyricsLinkLabel->setToolTip("Open lyrics");
    lyricsLinkLabel->installEventFilter(this);

    metaLayout->addWidget(authorLabel);
    metaLayout->addWidget(albumLabel);
    metaLayout->addWidget(lyricsLinkLabel);
    metaLayout->addStretch();

    infoLayout->addWidget(titleLabel);
    infoLayout->addLayout(metaLayout);
    mainLayout->addLayout(infoLayout, 1);

    durationLabel = new QLabel(formatDuration(0), this);
    durationLabel->setObjectName("songDurationLabel");
    durationLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    mainLayout->addWidget(durationLabel);
}

void SongItemWidget::applySongData(const Song& song) {
    const QString titleStr  = QString::fromStdString(song.getTitle());
    const QString authorStr = QString::fromStdString(song.getAuthor());
    const QString albumStr  = QString::fromStdString(song.getAlbum());

    titleLabel->setText(titleStr.isEmpty() ? "undefined" : titleStr);
    authorLabel->setText(QString("Author: %1").arg(authorStr.isEmpty() ? "undefined" : authorStr));
    albumLabel->setText(QString("Album: %1").arg(albumStr.isEmpty() ? "undefined" : albumStr));

    const auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(song.getDuration()).count();
    setDurationMs(durationMs);

    const std::optional<QImage> coverImg = song.getImage();
    if (coverImg.has_value() && !coverImg->isNull()) {
        setCover(QPixmap::fromImage(*coverImg));
    }
}

void SongItemWidget::setCover(const QPixmap& cover) {
    if (cover.isNull()) {
        return;
    }
    if (cover.width() == 56 && cover.height() == 56) {
        coverLabel->setPixmap(cover);
    } else {
        coverLabel->setPixmap(cover.scaled(56, 56, Qt::KeepAspectRatioByExpanding, Qt::FastTransformation));
    }
}

void SongItemWidget::setDurationMs(qint64 durationMs) {
    durationLabel->setText(formatDuration(durationMs));
}

void SongItemWidget::setThemeColors(const QString& textColor, const QString& mutedColor, const QString& linkColor) {
    setStyleSheet(QString(R"(
        QLabel#songTitleLabel {
            color: %1;
            font-size: 14px;
            font-weight: 600;
            background: transparent;
        }
        QLabel#songMetaLabel {
            color: %2;
            font-size: 12px;
            background: transparent;
        }
        QLabel#songDurationLabel {
            color: %2;
            font-size: 13px;
            background: transparent;
        }
        QLabel#songLyricsLabel {
            color: %3;
            font-size: 12px;
            font-weight: 500;
            text-decoration: none;
            background: transparent;
        }
        QLabel#songLyricsLabel:hover {
            text-decoration: underline;
        }
    )").arg(textColor, mutedColor, linkColor));
}

int SongItemWidget::getSongIndex() const {
    return songIndex;
}

bool SongItemWidget::eventFilter(QObject* watched, QEvent* event) {
    if (watched == lyricsLinkLabel && event->type() == QEvent::MouseButtonPress) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            emit lyricsClicked(songIndex);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

QString SongItemWidget::formatDuration(qint64 durationMs) {
    if (durationMs <= 0) {
        return "00:00";
    }

    const qint64 totalSeconds = durationMs / 1000;
    const qint64 minutes = totalSeconds / 60;
    const qint64 seconds = totalSeconds % 60;

    return QString("%1:%2")
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}