#include "StatsTab.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

StatsTab::StatsTab(QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 10, 8, 8);
    layout->setSpacing(10);

    auto* summaryRow = new QHBoxLayout();
    summaryRow->setSpacing(10);

    monthMinutesLabel = new QLabel("Month: 0 min", this);
    monthMinutesLabel->setObjectName("statCardLabel");
    summaryRow->addWidget(monthMinutesLabel, 1);

    yearMinutesLabel = new QLabel("Year: 0 min", this);
    yearMinutesLabel->setObjectName("statCardLabel");
    summaryRow->addWidget(yearMinutesLabel, 1);

    resetButton = new QPushButton("Reset stats", this);
    resetButton->setCursor(Qt::PointingHandCursor);
    resetButton->setToolTip("Clear all saved listening statistics");
    summaryRow->addWidget(resetButton);

    layout->addLayout(summaryRow);

    auto* topSongsTitle = new QLabel("Top 5 Songs", this);
    topSongsTitle->setObjectName("statSectionLabel");
    layout->addWidget(topSongsTitle);

    topSongsList = new QListWidget(this);
    topSongsList->setCursor(Qt::PointingHandCursor);
    topSongsList->setToolTip("Top 5 most played songs - click to play");
    topSongsList->setFixedHeight(235);
    layout->addWidget(topSongsList);

    auto* topArtistsTitle = new QLabel("Top 3 Artists", this);
    topArtistsTitle->setObjectName("statSectionLabel");
    layout->addWidget(topArtistsTitle);

    topArtistsList = new QListWidget(this);
    topArtistsList->setFixedHeight(115);
    topArtistsList->setToolTip("Top 3 most played artists");
    layout->addWidget(topArtistsList);

    layout->addStretch();

    connect(topSongsList, &QListWidget::itemClicked, this, &StatsTab::onTopSongItemClicked);
    connect(resetButton, &QPushButton::clicked, this, &StatsTab::onResetClicked);
}

QString StatsTab::formatMinutesFromMs(std::int64_t ms) {
    if (ms <= 0) {
        return "0 min";
    }
    const double minutes = static_cast<double>(ms) / 60000.0;
    if (minutes < 1.0) {
        return QString("< 1 min");
    }
    return QString("%1 min").arg(static_cast<long long>(minutes + 0.5));
}

void StatsTab::setStatsData(const QString& yearMonthLabel,
                            std::int64_t monthMs,
                            const QString& yearLabel,
                            std::int64_t yearMs,
                            const std::vector<SongPlayEntry>& topSongs,
                            const std::vector<ArtistPlayEntry>& topArtists) {
    if (monthMinutesLabel) {
        monthMinutesLabel->setText(
            QString("Month (%1): %2").arg(yearMonthLabel).arg(formatMinutesFromMs(monthMs))
        );
    }

    if (yearMinutesLabel) {
        yearMinutesLabel->setText(
            QString("Year (%1): %2").arg(yearLabel).arg(formatMinutesFromMs(yearMs))
        );
    }

    topSongsCache = topSongs;
    if (topSongsList) {
        topSongsList->clear();
        if (topSongsCache.empty()) {
            topSongsList->addItem("No listening data yet");
        } else {
            for (std::size_t i = 0; i < topSongsCache.size(); ++i) {
                const SongPlayEntry& e = topSongsCache[i];
                const QString title = QString::fromStdString(e.title);
                const QString author = QString::fromStdString(e.author);
                const QString label = (author.trimmed().isEmpty() || author == "undefined")
                    ? QString("#%1 %2 - %3").arg(i + 1).arg(title).arg(formatMinutesFromMs(e.msPlayed))
                    : QString("#%1 %2 - %3 (%4)").arg(i + 1).arg(author, title).arg(formatMinutesFromMs(e.msPlayed));
                auto* item = new QListWidgetItem(label, topSongsList);
                item->setData(Qt::UserRole, static_cast<int>(i));
            }
        }
    }

    if (topArtistsList) {
        topArtistsList->clear();
        if (topArtists.empty()) {
            topArtistsList->addItem("No artist listening data yet");
        } else {
            for (std::size_t i = 0; i < topArtists.size(); ++i) {
                const ArtistPlayEntry& e = topArtists[i];
                topArtistsList->addItem(
                    QString("#%1 %2 - %3")
                        .arg(i + 1)
                        .arg(QString::fromStdString(e.author))
                        .arg(formatMinutesFromMs(e.msPlayed))
                );
            }
        }
    }
}

void StatsTab::onTopSongItemClicked(QListWidgetItem* item) {
    if (!item) {
        return;
    }
    const int idx = item->data(Qt::UserRole).toInt();
    if (idx < 0 || idx >= static_cast<int>(topSongsCache.size())) {
        return;
    }
    emit songRequested(topSongsCache[static_cast<std::size_t>(idx)].filePath);
}

void StatsTab::onResetClicked() {
    emit resetRequested();
}