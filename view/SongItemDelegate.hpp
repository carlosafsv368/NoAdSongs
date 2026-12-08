#pragma once

#include "Song.hpp"
#include <QColor>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QStyledItemDelegate>
#include <functional>
#include <vector>

class SongItemDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    using CoverResolver = std::function<QPixmap(const Song&)>;

    explicit SongItemDelegate(const std::vector<Song>& songs, QObject* parent = nullptr);

    void setSongs(const std::vector<Song>& songs);
    void setCoverResolver(CoverResolver resolver);
    void setThemeColors(const QColor& hover,
                        const QColor& selected,
                        const QColor& textMain,
                        const QColor& textMuted,
                        const QColor& link);

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

    bool editorEvent(QEvent* event,
                     QAbstractItemModel* model,
                     const QStyleOptionViewItem& option,
                     const QModelIndex& index) override;

signals:
    void lyricsClicked(int visibleRow);
    void moreOptionsClicked(int visibleRow, const QPoint& globalPos);

private:
    const std::vector<Song>& songsRef;
    CoverResolver coverResolver;

    QColor hoverColor = QColor(42, 42, 50);
    QColor selectedColor = QColor(52, 52, 64);
    QColor mainTextColor = QColor(243, 244, 246);
    QColor mutedTextColor = QColor(156, 163, 175);
    QColor linkTextColor = QColor(147, 197, 253);

    static QRect moreButtonRect(const QRect& rowRect);
    static QRect lyricsLinkRect(const QRect& rowRect, const QFont& font);
};