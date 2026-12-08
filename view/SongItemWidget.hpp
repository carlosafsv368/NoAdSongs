#pragma once

#include "Song.hpp"

#include <QLabel>
#include <QPixmap>
#include <QString>
#include <QWidget>

class QEvent;
class QHBoxLayout;
class QVBoxLayout;

class SongItemWidget : public QWidget {
    Q_OBJECT

public:
    explicit SongItemWidget(int songIndex, const Song& song, QWidget* parent = nullptr);
    ~SongItemWidget() override = default;

    void setCover(const QPixmap& cover);
    void setDurationMs(qint64 durationMs);
    void setThemeColors(const QString& textColor, const QString& mutedColor, const QString& linkColor);

    int getSongIndex() const;

signals:
    void lyricsClicked(int songIndex);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    static QString formatDuration(qint64 durationMs);
    void setupUi();
    void applySongData(const Song& song);

    int songIndex;

    QHBoxLayout* mainLayout{nullptr};
    QVBoxLayout* infoLayout{nullptr};
    QHBoxLayout* metaLayout{nullptr};

    QLabel* coverLabel{nullptr};
    QLabel* titleLabel{nullptr};
    QLabel* authorLabel{nullptr};
    QLabel* albumLabel{nullptr};
    QLabel* lyricsLinkLabel{nullptr};
    QLabel* durationLabel{nullptr};
};