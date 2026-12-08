#include "SongItemDelegate.hpp"

#include <QAbstractItemView>
#include <QCursor>
#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QString>
#include <chrono>
#include <cstddef>

namespace {
bool hasSongLyrics(const Song& song) {
    return !QString::fromStdString(song.getLyrics()).trimmed().isEmpty();
}

bool isValidCover(const QPixmap& pm) {
    return !pm.isNull() && pm.width() > 2 && pm.height() > 2;
}
} // namespace

SongItemDelegate::SongItemDelegate(const std::vector<Song>& songs, QObject* parent)
    : QStyledItemDelegate(parent)
    , songsRef(songs) {}

void SongItemDelegate::setSongs(const std::vector<Song>& songs) {
    Q_UNUSED(songs);
    if (auto* view = qobject_cast<QAbstractItemView*>(parent())) {
        if (view->viewport()) {
            view->viewport()->update();
        }
    }
}

void SongItemDelegate::setCoverResolver(CoverResolver resolver) {
    coverResolver = std::move(resolver);
}

void SongItemDelegate::setThemeColors(const QColor& hover,
                                    const QColor& selected,
                                    const QColor& textMain,
                                    const QColor& textMuted,
                                    const QColor& link) {
    if (hover.isValid()) hoverColor = hover;
    if (selected.isValid()) selectedColor = selected;
    if (textMain.isValid()) mainTextColor = textMain;
    if (textMuted.isValid()) mutedTextColor = textMuted;
    if (link.isValid()) linkTextColor = link;
}

QRect SongItemDelegate::moreButtonRect(const QRect& rowRect) {
    return QRect(rowRect.right() - 40, rowRect.top() + (rowRect.height() - 28) / 2, 28, 28);
}

QRect SongItemDelegate::lyricsLinkRect(const QRect& rowRect, const QFont& font) {
    const QFontMetrics fm(font);
    const QString text = "Lyrics";
    const int w = fm.horizontalAdvance(text) + 10;
    const int h = fm.height() + 6;
    const QRect moreR = moreButtonRect(rowRect);
    return QRect(moreR.left() - w - 12, rowRect.top() + (rowRect.height() - h) / 2, w, h);
}

void SongItemDelegate::paint(QPainter* painter,
                             const QStyleOptionViewItem& option,
                             const QModelIndex& index) const {
    if (!painter || !index.isValid()) {
        return;
    }

    const int row = index.row();
    if (row < 0 || row >= static_cast<int>(songsRef.size())) {
        return;
    }

    const Song& song = songsRef[static_cast<std::size_t>(row)];
    const QRect r = option.rect;
    const bool rowHovered = (option.state & QStyle::State_MouseOver);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (option.state & QStyle::State_Selected) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(selectedColor);
        painter->drawRoundedRect(r.adjusted(2, 2, -2, -2), 6, 6);
    } else if (rowHovered) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(hoverColor);
        painter->drawRoundedRect(r.adjusted(2, 2, -2, -2), 6, 6);
    }

    const QRect coverRect(r.left() + 12, r.top() + 12, 48, 48);
    const QPixmap coverPm = coverResolver ? coverResolver(song) : QPixmap();
    if (isValidCover(coverPm)) {
        const QPixmap scaled = coverPm.scaled(
            48, 48, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation
        );
        QPainterPath clipPath;
        clipPath.addRoundedRect(coverRect, 6, 6);
        painter->setClipPath(clipPath);
        painter->drawPixmap(coverRect, scaled);
        painter->setClipping(false);
    } else {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(60, 60, 70));
        painter->drawRoundedRect(coverRect, 6, 6);
    }

    const bool canShowLyrics = hasSongLyrics(song);
    const QRect lyricsR = lyricsLinkRect(r, option.font);
    const QRect moreR = moreButtonRect(r);
    const int textLeft = coverRect.right() + 14;
    const int textRight = canShowLyrics ? (lyricsR.left() - 12) : (moreR.left() - 12);
    const int textWidth = qMax(40, textRight - textLeft);

    QFont titleFont = option.font;
    titleFont.setPointSize(qMax(10, titleFont.pointSize() + 1));
    titleFont.setBold(true);

    QFont subFont = option.font;
    subFont.setPointSize(qMax(9, subFont.pointSize() - 1));

    const QString title = QString::fromStdString(song.getTitle());
    const QString author = QString::fromStdString(song.getAuthor());
    const QString album = QString::fromStdString(song.getAlbum());

    const auto totalSec = std::chrono::duration_cast<std::chrono::seconds>(song.getDuration()).count();
    const QString durText = (totalSec > 0)
        ? QString("%1:%2")
              .arg(totalSec / 60, 2, 10, QChar('0'))
              .arg(totalSec % 60, 2, 10, QChar('0'))
        : QString("00:00");

    QString subtitle;
    if (!author.isEmpty() && author != "undefined") {
        subtitle = author;
    }
    if (!album.isEmpty() && album != "undefined") {
        subtitle = subtitle.isEmpty() ? album : QString("%1 • %2").arg(subtitle, album);
    }
    subtitle = subtitle.isEmpty() ? durText : QString("%1 • %2").arg(subtitle, durText);

    painter->setFont(titleFont);
    painter->setPen(mainTextColor);
    const QFontMetrics titleFm(titleFont);
    painter->drawText(
        QRect(textLeft, r.top() + 13, textWidth, titleFm.height()),
        Qt::AlignLeft | Qt::AlignVCenter,
        titleFm.elidedText(title, Qt::ElideRight, textWidth)
    );

    painter->setFont(subFont);
    painter->setPen(mutedTextColor);
    const QFontMetrics subFm(subFont);
    painter->drawText(
        QRect(textLeft, r.top() + 38, textWidth, subFm.height()),
        Qt::AlignLeft | Qt::AlignVCenter,
        subFm.elidedText(subtitle, Qt::ElideRight, textWidth)
    );

    bool lyricsHovered = false;
    bool moreHovered = false;
    if (rowHovered) {
        const QWidget* vp = qobject_cast<const QWidget*>(option.widget);
        const QWidget* target = vp ? vp : qobject_cast<const QWidget*>(parent());
        if (target) {
            const QPoint localPos = target->mapFromGlobal(QCursor::pos());
            lyricsHovered = canShowLyrics && lyricsR.contains(localPos);
            moreHovered = moreR.contains(localPos);
        }
    }

    if (canShowLyrics) {
        QFont lyricsFont = subFont;
        lyricsFont.setUnderline(lyricsHovered);
        painter->setFont(lyricsFont);
        painter->setPen(lyricsHovered ? linkTextColor.lighter(125) : linkTextColor);
        painter->drawText(lyricsR, Qt::AlignCenter, "Lyrics");
    }

    if (moreHovered) {
        QColor btnHoverBg = selectedColor.lighter(120);
        btnHoverBg.setAlpha(210);
        painter->setPen(QPen(linkTextColor.lighter(115), 1));
        painter->setBrush(btnHoverBg);
        painter->drawRoundedRect(moreR, 6, 6);
    }

    painter->setPen(moreHovered ? linkTextColor.lighter(125) : mainTextColor);
    painter->setFont(titleFont);
    painter->drawText(moreR, Qt::AlignCenter, "⋮");

    painter->restore();
}

bool SongItemDelegate::editorEvent(QEvent* event,
                                   QAbstractItemModel* model,
                                   const QStyleOptionViewItem& option,
                                   const QModelIndex& index) {
    Q_UNUSED(model);
    if (!event || !index.isValid()) {
        return false;
    }

    if (event->type() == QEvent::MouseMove) {
        if (QWidget* w = const_cast<QWidget*>(option.widget)) {
            w->update(option.rect);
        }
        return false;
    }

    if (event->type() == QEvent::MouseButtonRelease) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton) {
            const int row = index.row();
            const QRect moreR = moreButtonRect(option.rect);
            if (moreR.contains(me->pos())) {
                emit moreOptionsClicked(row, me->globalPosition().toPoint());
                return true;
            }

            if (row >= 0 && row < static_cast<int>(songsRef.size()) &&
                hasSongLyrics(songsRef[static_cast<std::size_t>(row)])) {
                const QRect lyricsR = lyricsLinkRect(option.rect, option.font);
                if (lyricsR.contains(me->pos())) {
                    emit lyricsClicked(row);
                    return true;
                }
            }
        }
    }

    return false;
}