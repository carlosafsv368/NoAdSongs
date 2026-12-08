#pragma once

#include "ListeningStats.hpp"
#include <QListWidgetItem>
#include <QString>
#include <QWidget>
#include <cstdint>
#include <string>
#include <vector>

class QLabel;
class QListWidget;
class QPushButton;

class StatsTab : public QWidget {
    Q_OBJECT

public:
    explicit StatsTab(QWidget* parent = nullptr);

    void setStatsData(const QString& yearMonthLabel,
                      std::int64_t monthMs,
                      const QString& yearLabel,
                      std::int64_t yearMs,
                      const std::vector<SongPlayEntry>& topSongs,
                      const std::vector<ArtistPlayEntry>& topArtists);

signals:
    void songRequested(const std::string& filePath);
    void resetRequested();

private slots:
    void onTopSongItemClicked(QListWidgetItem* item);
    void onResetClicked();

private:
    std::vector<SongPlayEntry> topSongsCache;

    QLabel* monthMinutesLabel = nullptr;
    QLabel* yearMinutesLabel = nullptr;
    QListWidget* topSongsList = nullptr;
    QListWidget* topArtistsList = nullptr;
    QPushButton* resetButton = nullptr;

    static QString formatMinutesFromMs(std::int64_t ms);
};