#include "HomePage.hpp"
#include "Controller.hpp"
#include "LibraryLoader.hpp"
#include "Player.hpp"
#include "SongItemDelegate.hpp"
#include "StatsTab.hpp"

#include <QApplication>
#include <QByteArray>
#include <QCloseEvent>
#include <QColor>
#include <QComboBox>
#include <QCursor>
#include <QDate>
#include <QDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRect>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QSize>
#include <QSizePolicy>
#include <QSlider>
#include <QString>
#include <QStyleFactory>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <set>
#include <unordered_map>

namespace {
constexpr int kDefaultWindowWidth = 1180;
constexpr int kDefaultWindowHeight = 760;
bool browseTabsDirty = true;

bool isValidImage(const QPixmap& pm) {
    return !pm.isNull() && pm.width() > 2 && pm.height() > 2;
}

QString formatTotalDuration(std::int64_t ms) {
    if (ms <= 0) {
        return "00:00";
    }
    const std::int64_t totalSec = ms / 1000;
    const std::int64_t hours = totalSec / 3600;
    const std::int64_t mins = (totalSec % 3600) / 60;
    const std::int64_t secs = totalSec % 60;
    if (hours > 0) {
        return QString("%1:%2:%3")
            .arg(hours, 2, 10, QChar('0'))
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'));
    }
    return QString("%1:%2")
        .arg(mins, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'));
}

void clearLayoutWidgets(QLayout* layout) {
    if (!layout) {
        return;
    }
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->deleteLater();
        }
        if (QLayout* childLayout = item->layout()) {
            clearLayoutWidgets(childLayout);
        }
        delete item;
    }
}
} // namespace

HomePage::HomePage(Controller& controller, QWidget* parent)
    : QWidget(parent)
    , controller(controller) {
    browseTabsDirty = true;
    setupContainers();
    setupHeader();
    setupFilterBar();
    setupProgressBar();
    setupTabs();
    setupControlBar();
    restoreSortPreference();
    restoreThemePreference();
    restoreWindowSizePreference();
    connectPlayerSignals();
    applyTooltips();
    applyStyles();
    updateNowPlayingUI();
    refreshStatsView();

    const std::filesystem::path iconPath = std::filesystem::current_path() / "icon" / "icon.png";
    QPixmap rawIcon(QString::fromStdWString(iconPath.wstring()));
    if (!rawIcon.isNull()) {
        const QPixmap crispIcon = rawIcon.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation);
        if (QWidget* topWin = window() ? window() : this) {
            topWin->setWindowIcon(QIcon(crispIcon));
        }
        setWindowIcon(QIcon(crispIcon));
    }

    connect(themeToggleButton, &QPushButton::clicked, this, &HomePage::onThemeToggleClicked);
    connect(loadFolderButton, &QPushButton::clicked, this, &HomePage::onLoadFolderClicked);
    connect(songList, &QListWidget::itemClicked, this, &HomePage::onSongItemClicked);
    connect(searchInput, &QLineEdit::textChanged, this, &HomePage::onSearchTextChanged);
    connect(sortComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &HomePage::onSortCriteriaChanged);
    connect(sortDirectionButton, &QPushButton::clicked, this, &HomePage::onSortDirectionClicked);
    connect(tabWidget, &QTabWidget::currentChanged, this, &HomePage::onTabChanged);

    connect(prevButton, &QPushButton::clicked, this, &HomePage::onPreviousClicked);
    connect(playPauseButton, &QPushButton::clicked, this, &HomePage::onPlayPauseClicked);
    connect(nextButton, &QPushButton::clicked, this, &HomePage::onNextClicked);
    connect(shuffleButton, &QPushButton::clicked, this, &HomePage::onShuffleClicked);
    connect(repeatSongButton, &QPushButton::clicked, this, &HomePage::onRepeatSongClicked);
    connect(repeatListButton, &QPushButton::clicked, this, &HomePage::onRepeatListClicked);
    connect(volumeSlider, &QSlider::valueChanged, this, &HomePage::onVolumeChanged);

    connect(progressSlider, &QSlider::sliderPressed, this, &HomePage::onProgressSliderPressed);
    connect(progressSlider, &QSlider::sliderReleased, this, &HomePage::onProgressSliderReleased);
    connect(progressSlider, &QSlider::sliderMoved, this, &HomePage::onProgressSliderMoved);

    QTimer::singleShot(0, this, &HomePage::startInitialLibraryLoad);
}

HomePage::~HomePage() {
    saveWindowSizePreference();
    controller.saveAllState();
}

void HomePage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (!restoringWindowGeometry && isVisible()) {
        saveWindowSizePreference();
    }
}

void HomePage::closeEvent(QCloseEvent* event) {
    saveWindowSizePreference();
    controller.saveAllState();
    QWidget::closeEvent(event);
}

void HomePage::restoreSortPreference() {
    const SortPreference pref = controller.getSortPreference();
    currentSortField = static_cast<SortField>(std::clamp(pref.sortField, 0, 3));
    sortDescending = pref.descending;

    if (sortComboBox) {
        const int idx = sortComboBox->findData(static_cast<int>(currentSortField));
        if (idx >= 0) {
            sortComboBox->blockSignals(true);
            sortComboBox->setCurrentIndex(idx);
            sortComboBox->blockSignals(false);
        }
    }
    updateSortButtonText();
}

void HomePage::restoreThemePreference() {
    QSettings settings("NoAdSongs", "Library");
    const bool isLight = settings.value("ui/light_theme", false).toBool();
    currentTheme = isLight ? Theme::Light : Theme::Dark;
    updateThemeButtonText();
}

void HomePage::restoreWindowSizePreference() {
    restoringWindowGeometry = true;

    QSettings settings("NoAdSongs", "Library");
    const QByteArray savedGeom = settings.value("ui/window_geometry").toByteArray();
    QWidget* topWin = window() ? window() : this;

    if (!savedGeom.isEmpty() && topWin->restoreGeometry(savedGeom)) {
        if (QScreen* scr = topWin->screen() ? topWin->screen() : QGuiApplication::primaryScreen()) {
            const QRect avail = scr->availableGeometry();
            QSize curSize = topWin->size();
            const int clampedW = std::min(curSize.width(), avail.width());
            const int clampedH = std::min(curSize.height(), avail.height());
            if (clampedW != curSize.width() || clampedH != curSize.height()) {
                topWin->resize(clampedW, clampedH);
            }
        }
        restoringWindowGeometry = false;
        return;
    }

    int targetW = kDefaultWindowWidth;
    int targetH = kDefaultWindowHeight;
    if (QScreen* scr = topWin->screen() ? topWin->screen() : QGuiApplication::primaryScreen()) {
        const QRect avail = scr->availableGeometry();
        targetW = std::min(kDefaultWindowWidth, avail.width());
        targetH = std::min(kDefaultWindowHeight, avail.height());
    }
    topWin->resize(targetW, targetH);

    restoringWindowGeometry = false;
}

void HomePage::saveWindowSizePreference() {
    if (restoringWindowGeometry) {
        return;
    }
    QWidget* topWin = window() ? window() : this;
    QSettings settings("NoAdSongs", "Library");
    settings.setValue("ui/window_geometry", topWin->saveGeometry());
    settings.sync();
}

void HomePage::updateThemeButtonText() {
    if (!themeToggleButton) {
        return;
    }
    themeToggleButton->setText(currentTheme == Theme::Dark ? "Light Theme" : "Dark Theme");
}

void HomePage::onThemeToggleClicked() {
    currentTheme = (currentTheme == Theme::Dark) ? Theme::Light : Theme::Dark;

    QSettings settings("NoAdSongs", "Library");
    settings.setValue("ui/light_theme", currentTheme == Theme::Light);
    settings.sync();

    updateThemeButtonText();
    applyTheme(currentTheme);
}

void HomePage::connectPlayerSignals() {
    QMediaPlayer* mp = Player::getInstance().getMediaPlayer();
    if (!mp) {
        return;
    }

    connect(mp, &QMediaPlayer::sourceChanged, this, [this](const QUrl&) {
        lastReportedPosMs = 0;
    });

    connect(mp, &QMediaPlayer::positionChanged, this, &HomePage::onPositionChanged);
    connect(mp, &QMediaPlayer::durationChanged, this, &HomePage::onDurationChanged);
    connect(mp, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state != QMediaPlayer::PlayingState) {
            controller.saveAllState();
            refreshStatsView();
        }
        updateNowPlayingUI();
    });
    connect(mp, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia) {
            controller.saveAllState();
            lastReportedPosMs = 0;

            if (repeatCurrentSong) {
                Player::getInstance().setPositionMs(0);
                Player::getInstance().play();
            } else {
                Player::getInstance().next();
                if (!repeatCurrentList && !Player::getInstance().isPlayingState()) {
                    Player::getInstance().setPositionMs(0);
                }
            }

            syncSelectionToPlayingTrack();
            updateNowPlayingUI();
            refreshStatsView();
        }
    });
}

void HomePage::setupContainers() {
    mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(16, 16, 16, 16);
    mainLayout->setSpacing(12);

    headerLayout = new QHBoxLayout();
    headerLayout->setSpacing(10);

    filterBarLayout = new QHBoxLayout();
    filterBarLayout->setSpacing(8);

    mainLayout->addLayout(headerLayout);
    mainLayout->addLayout(filterBarLayout);
}

void HomePage::setupHeader() {
    titleLabel = new QLabel("Library", this);
    headerLayout->addWidget(titleLabel);

    headerLayout->addStretch();

    themeToggleButton = new QPushButton("Light Theme", this);
    themeToggleButton->setCursor(Qt::PointingHandCursor);
    headerLayout->addWidget(themeToggleButton);

    loadFolderButton = new QPushButton("Load folder", this);
    loadFolderButton->setCursor(Qt::PointingHandCursor);
    headerLayout->addWidget(loadFolderButton);
}

void HomePage::setupFilterBar() {
    searchInput = new QLineEdit(this);
    searchInput->setPlaceholderText("Search songs...");
    searchInput->setClearButtonEnabled(true);
    filterBarLayout->addWidget(searchInput, 1);

    sortComboBox = new QComboBox(this);
    sortComboBox->addItem("Title", static_cast<int>(SortField::Title));
    sortComboBox->addItem("Author", static_cast<int>(SortField::Author));
    sortComboBox->addItem("Album", static_cast<int>(SortField::Album));
    sortComboBox->addItem("Duration", static_cast<int>(SortField::Duration));
    sortComboBox->setCursor(Qt::PointingHandCursor);
    filterBarLayout->addWidget(sortComboBox);

    sortDirectionButton = new QPushButton(this);
    sortDirectionButton->setCursor(Qt::PointingHandCursor);
    updateSortButtonText();
    filterBarLayout->addWidget(sortDirectionButton);
}

void HomePage::setupProgressBar() {
    loadingProgressBar = new QProgressBar(this);
    loadingProgressBar->setRange(0, 100);
    loadingProgressBar->setValue(0);
    loadingProgressBar->setTextVisible(true);
    loadingProgressBar->setFormat("Loading library... %p%");
    loadingProgressBar->setFixedHeight(20);
    loadingProgressBar->hide();

    mainLayout->addWidget(loadingProgressBar);
}

QString HomePage::groupPrefixKey(GroupKind kind, const QString& key) {
    const QString kindTag = (kind == GroupKind::Playlists)
        ? "playlist"
        : (kind == GroupKind::Authors ? "author" : "album");
    return QString("%1::%2").arg(kindTag, key);
}

HomePage::GroupSortState HomePage::getGroupSortState(GroupKind kind, const QString& key) const {
    if (key.isEmpty()) {
        return GroupSortState{};
    }
    const std::string compStd = groupPrefixKey(kind, key).toStdString();
    const auto it = groupSortByCompositeKey.find(compStd);
    if (it != groupSortByCompositeKey.end()) {
        return it->second;
    }

    const QString kindTag = (kind == GroupKind::Playlists)
        ? "playlist_sort"
        : (kind == GroupKind::Authors ? "author_sort" : "album_sort");
    const QString b64 = QString::fromUtf8(QByteArray::fromStdString(key.toStdString()).toBase64());
    QSettings settings("NoAdSongs", "Library");
    const QString groupPrefix = QString("%1/%2/").arg(kindTag, b64);

    GroupSortState state;
    state.field = static_cast<SortField>(std::clamp(settings.value(groupPrefix + "field", 0).toInt(), 0, 3));
    state.descending = settings.value(groupPrefix + "desc", false).toBool();
    return state;
}

void HomePage::setGroupSortState(GroupKind kind, const QString& key, SortField field, bool descending) {
    if (key.isEmpty()) {
        return;
    }
    const std::string compStd = groupPrefixKey(kind, key).toStdString();
    const GroupSortState state{field, descending};
    groupSortByCompositeKey[compStd] = state;

    const QString kindTag = (kind == GroupKind::Playlists)
        ? "playlist_sort"
        : (kind == GroupKind::Authors ? "author_sort" : "album_sort");
    const QString b64 = QString::fromUtf8(QByteArray::fromStdString(key.toStdString()).toBase64());
    QSettings settings("NoAdSongs", "Library");
    const QString groupPrefix = QString("%1/%2/").arg(kindTag, b64);
    settings.setValue(groupPrefix + "field", static_cast<int>(field));
    settings.setValue(groupPrefix + "desc", descending);
    settings.sync();
}

void HomePage::syncGroupDetailControls(GroupKind kind, const QString& key) {
    GroupedTabUi* ui = (kind == GroupKind::Playlists)
        ? &playlistsUi
        : (kind == GroupKind::Authors ? &authorsUi : &albumsUi);
    if (!ui) {
        return;
    }

    const GroupSortState st = getGroupSortState(kind, key);
    if (ui->localSortComboBox) {
        const int idx = ui->localSortComboBox->findData(static_cast<int>(st.field));
        if (idx >= 0) {
            ui->localSortComboBox->blockSignals(true);
            ui->localSortComboBox->setCurrentIndex(idx);
            ui->localSortComboBox->blockSignals(false);
        }
    }
    if (ui->localSortDirButton) {
        if (st.field == SortField::Duration) {
            ui->localSortDirButton->setText(st.descending ? "Longest first" : "Shortest first");
        } else {
            ui->localSortDirButton->setText(st.descending ? "Z -> A" : "A -> Z");
        }
    }
    if (ui->localSearchInput) {
        const std::string compStd = groupPrefixKey(kind, key).toStdString();
        const QString savedFilter = groupSearchByCompositeKey[compStd];
        ui->localSearchInput->blockSignals(true);
        ui->localSearchInput->setText(savedFilter);
        ui->localSearchInput->blockSignals(false);
    }
}

void HomePage::syncSelectionToPlayingTrack() {
    syncListSelectionToCurrentTrack();

    const std::optional<Song> cur = Player::getInstance().getCurrentSong();
    const std::string curPath = cur.has_value() ? cur->getFilePath().generic_string() : std::string();

    auto syncOneList = [&curPath](bool inDetail, QListWidget* list, const std::vector<Song>& songs) {
        if (!inDetail || !list) {
            return;
        }
        if (curPath.empty()) {
            list->clearSelection();
            return;
        }
        for (int i = 0; i < static_cast<int>(songs.size()); ++i) {
            if (songs[static_cast<std::size_t>(i)].getFilePath().generic_string() == curPath) {
                list->setCurrentRow(i);
                if (QListWidgetItem* it = list->item(i)) {
                    list->scrollToItem(it);
                }
                return;
            }
        }
        list->clearSelection();
    };

    syncOneList(playlistInDetail, playlistsUi.songsList, playlistGroupSongs);
    syncOneList(authorInDetail, authorsUi.songsList, authorGroupSongs);
    syncOneList(albumInDetail, albumsUi.songsList, albumGroupSongs);
}

void HomePage::wireGroupSongList(GroupKind kind, GroupedTabUi& ui, std::vector<Song>& songsBuffer) {
    ui.songsDelegate = new SongItemDelegate(songsBuffer, ui.songsList);
    ui.songsDelegate->setCoverResolver([this](const Song& s) {
        return controller.getCoverForSong(s);
    });
    ui.songsList->setItemDelegate(ui.songsDelegate);

    connect(ui.songsDelegate, &SongItemDelegate::lyricsClicked, this, [kind, this](int row) {
        const std::vector<Song>& buf = (kind == GroupKind::Playlists)
            ? playlistGroupSongs
            : (kind == GroupKind::Authors ? authorGroupSongs : albumGroupSongs);
        if (row >= 0 && row < static_cast<int>(buf.size())) {
            showLyricsDialog(buf[static_cast<std::size_t>(row)]);
        }
    });

    connect(ui.songsDelegate, &SongItemDelegate::moreOptionsClicked, this, [kind, this](int row, const QPoint& pos) {
        const std::vector<Song>& buf = (kind == GroupKind::Playlists)
            ? playlistGroupSongs
            : (kind == GroupKind::Authors ? authorGroupSongs : albumGroupSongs);
        if (row >= 0 && row < static_cast<int>(buf.size())) {
            openSongContextMenu(buf[static_cast<std::size_t>(row)], pos);
        }
    });

    connect(ui.songsList, &QListWidget::itemClicked, this, [kind, &ui, this](QListWidgetItem* item) {
        const int row = item ? ui.songsList->row(item) : ui.songsList->currentRow();
        if (row < 0) {
            return;
        }
        const std::vector<Song>& buf = (kind == GroupKind::Playlists)
            ? playlistGroupSongs
            : (kind == GroupKind::Authors ? authorGroupSongs : albumGroupSongs);
        if (row >= static_cast<int>(buf.size())) {
            return;
        }
        lastReportedPosMs = 0;
        Player::getInstance().setPlaylist(buf);
        ui.songsList->setCurrentRow(row);
        Player::getInstance().playAt(row);
        updateNowPlayingUI();
        syncSelectionToPlayingTrack();
    });
}

void HomePage::buildGroupedTabUi(GroupKind kind, const QString& headerTitle, GroupedTabUi& ui) {
    ui.root = new QWidget(tabWidget);
    auto* layout = new QVBoxLayout(ui.root);
    layout->setContentsMargins(8, 12, 8, 8);
    layout->setSpacing(10);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(6);

    ui.backButton = new QPushButton("Back", ui.root);
    ui.backButton->setCursor(Qt::PointingHandCursor);
    ui.backButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui.backButton->hide();
    topRow->addWidget(ui.backButton);

    ui.titleLabel = new QLabel(headerTitle, ui.root);
    ui.titleLabel->setObjectName("statSectionLabel");
    topRow->addWidget(ui.titleLabel, 1);

    ui.durationLabel = new QLabel(ui.root);
    ui.durationLabel->setObjectName("controlMetaLabel");
    ui.durationLabel->hide();
    topRow->addWidget(ui.durationLabel);

    ui.localSearchInput = new QLineEdit(ui.root);
    ui.localSearchInput->setPlaceholderText("Search...");
    ui.localSearchInput->setClearButtonEnabled(true);
    ui.localSearchInput->setFixedWidth(150);
    ui.localSearchInput->hide();
    topRow->addWidget(ui.localSearchInput);

    ui.localSortComboBox = new QComboBox(ui.root);
    ui.localSortComboBox->addItem("Title", static_cast<int>(SortField::Title));
    ui.localSortComboBox->addItem("Author", static_cast<int>(SortField::Author));
    ui.localSortComboBox->addItem("Album", static_cast<int>(SortField::Album));
    ui.localSortComboBox->addItem("Duration", static_cast<int>(SortField::Duration));
    ui.localSortComboBox->setCursor(Qt::PointingHandCursor);
    ui.localSortComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui.localSortComboBox->hide();
    topRow->addWidget(ui.localSortComboBox);

    ui.localSortDirButton = new QPushButton("A -> Z", ui.root);
    ui.localSortDirButton->setCursor(Qt::PointingHandCursor);
    ui.localSortDirButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui.localSortDirButton->hide();
    topRow->addWidget(ui.localSortDirButton);

    connect(ui.localSearchInput, &QLineEdit::textChanged, this, [this, kind](const QString& txt) {
        const QString key = (kind == GroupKind::Playlists)
            ? currentPlaylistKey
            : (kind == GroupKind::Authors ? currentAuthorKey : currentAlbumKey);
        const bool inDet = (kind == GroupKind::Playlists)
            ? playlistInDetail
            : (kind == GroupKind::Authors ? authorInDetail : albumInDetail);
        if (!inDet || key.isEmpty()) {
            return;
        }
        groupSearchByCompositeKey[groupPrefixKey(kind, key).toStdString()] = txt;
        rebuildGroupSongsForKind(kind);
    });

    connect(ui.localSortComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, kind, &ui](int idx) {
        const QString key = (kind == GroupKind::Playlists)
            ? currentPlaylistKey
            : (kind == GroupKind::Authors ? currentAuthorKey : currentAlbumKey);
        const bool inDet = (kind == GroupKind::Playlists)
            ? playlistInDetail
            : (kind == GroupKind::Authors ? authorInDetail : albumInDetail);
        if (!inDet || key.isEmpty() || idx < 0 || !ui.localSortComboBox) {
            return;
        }
        const SortField f = static_cast<SortField>(ui.localSortComboBox->itemData(idx).toInt());
        const GroupSortState cur = getGroupSortState(kind, key);
        setGroupSortState(kind, key, f, cur.descending);
        syncGroupDetailControls(kind, key);
        rebuildGroupSongsForKind(kind);
    });

    connect(ui.localSortDirButton, &QPushButton::clicked, this, [this, kind]() {
        const QString key = (kind == GroupKind::Playlists)
            ? currentPlaylistKey
            : (kind == GroupKind::Authors ? currentAuthorKey : currentAlbumKey);
        const bool inDet = (kind == GroupKind::Playlists)
            ? playlistInDetail
            : (kind == GroupKind::Authors ? authorInDetail : albumInDetail);
        if (!inDet || key.isEmpty()) {
            return;
        }
        const GroupSortState cur = getGroupSortState(kind, key);
        setGroupSortState(kind, key, cur.field, !cur.descending);
        syncGroupDetailControls(kind, key);
        rebuildGroupSongsForKind(kind);
    });

    if (kind == GroupKind::Playlists) {
        ui.addSongsButton = new QPushButton("+ Add songs", ui.root);
        ui.addSongsButton->setCursor(Qt::PointingHandCursor);
        ui.addSongsButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        ui.addSongsButton->hide();
        topRow->addWidget(ui.addSongsButton);

        ui.importFolderButton = new QPushButton("Import folder", ui.root);
        ui.importFolderButton->setCursor(Qt::PointingHandCursor);
        ui.importFolderButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        ui.importFolderButton->hide();
        topRow->addWidget(ui.importFolderButton);

        ui.createPlaylistButton = new QPushButton("+ New playlist", ui.root);
        ui.createPlaylistButton->setCursor(Qt::PointingHandCursor);
        ui.createPlaylistButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        topRow->addWidget(ui.createPlaylistButton);

        connect(ui.addSongsButton, &QPushButton::clicked, this, &HomePage::onAddSongsToCurrentPlaylist);
        connect(ui.importFolderButton, &QPushButton::clicked, this, &HomePage::onImportFolderToCurrentPlaylist);
        connect(ui.createPlaylistButton, &QPushButton::clicked, this, &HomePage::onCreatePlaylistRequested);
    }

    layout->addLayout(topRow);

    ui.groupsScrollArea = new QScrollArea(ui.root);
    ui.groupsScrollArea->setWidgetResizable(true);
    ui.groupsScrollArea->setFrameShape(QFrame::NoFrame);

    ui.groupsContainer = new QWidget(ui.groupsScrollArea);
    ui.groupsLayout = new QVBoxLayout(ui.groupsContainer);
    ui.groupsLayout->setContentsMargins(0, 0, 0, 0);
    ui.groupsLayout->setSpacing(6);
    ui.groupsLayout->addStretch(1);
    ui.groupsScrollArea->setWidget(ui.groupsContainer);

    layout->addWidget(ui.groupsScrollArea, 1);

    ui.songsList = new QListWidget(ui.root);
    ui.songsList->setCursor(Qt::PointingHandCursor);
    ui.songsList->setMouseTracking(true);
    ui.songsList->viewport()->setMouseTracking(true);
    ui.songsList->hide();

    std::vector<Song>& songsRef = (kind == GroupKind::Playlists)
        ? playlistGroupSongs
        : (kind == GroupKind::Authors ? authorGroupSongs : albumGroupSongs);
    wireGroupSongList(kind, ui, songsRef);

    layout->addWidget(ui.songsList, 1);

    connect(ui.backButton, &QPushButton::clicked, this, [this, kind]() {
        clearGroupView(kind);
    });
}

void HomePage::setupTabs() {
    tabWidget = new QTabWidget(this);
    tabWidget->setDocumentMode(true);
    if (QTabBar* bar = tabWidget->tabBar()) {
        bar->setExpanding(false);
        bar->setDrawBase(false);
    }

    homeTab = new QWidget(tabWidget);
    QVBoxLayout* homeLayout = new QVBoxLayout(homeTab);
    homeLayout->setContentsMargins(0, 10, 0, 0);
    songList = new QListWidget(homeTab);
    songList->setCursor(Qt::PointingHandCursor);
    songList->setMouseTracking(true);
    songList->viewport()->setMouseTracking(true);

    songDelegate = new SongItemDelegate(visibleSongs, songList);
    songDelegate->setCoverResolver([this](const Song& s) {
        return controller.getCoverForSong(s);
    });
    songList->setItemDelegate(songDelegate);

    connect(songDelegate, &SongItemDelegate::lyricsClicked, this, [this](int visibleRow) {
        if (visibleRow >= 0 && visibleRow < static_cast<int>(visibleSongs.size())) {
            showLyricsDialog(visibleSongs[static_cast<std::size_t>(visibleRow)]);
        }
    });

    connect(songDelegate, &SongItemDelegate::moreOptionsClicked, this, &HomePage::onMoreOptionsClicked);

    homeLayout->addWidget(songList);

    buildGroupedTabUi(GroupKind::Playlists, "Playlists", playlistsUi);
    buildGroupedTabUi(GroupKind::Authors, "Authors", authorsUi);
    buildGroupedTabUi(GroupKind::Albums, "Albums", albumsUi);

    statsTab = new StatsTab(tabWidget);
    connect(statsTab, &StatsTab::songRequested, this, &HomePage::onTopSongRequested);
    connect(statsTab, &StatsTab::resetRequested, this, &HomePage::onStatsResetRequested);

    tabWidget->addTab(homeTab, "Home");
    tabWidget->addTab(playlistsUi.root, "Playlists");
    tabWidget->addTab(authorsUi.root, "Authors");
    tabWidget->addTab(albumsUi.root, "Albums");
    tabWidget->addTab(statsTab, "Stats");

    mainLayout->addWidget(tabWidget, 1);
}

void HomePage::setupControlBar() {
    controlBar = new QFrame(this);
    controlBar->setObjectName("controlBar");

    auto* outerLayout = new QVBoxLayout(controlBar);
    outerLayout->setContentsMargins(12, 10, 12, 10);
    outerLayout->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(8);

    currentTrackLabel = new QLabel("No track playing", controlBar);
    currentTrackLabel->setObjectName("currentTrackLabel");
    topRow->addWidget(currentTrackLabel, 1);

    prevButton = new QPushButton("Prev", controlBar);
    prevButton->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(prevButton);

    playPauseButton = new QPushButton("Play", controlBar);
    playPauseButton->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(playPauseButton);

    nextButton = new QPushButton("Next", controlBar);
    nextButton->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(nextButton);

    shuffleButton = new QPushButton("Shuffle: Off", controlBar);
    shuffleButton->setCheckable(true);
    shuffleButton->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(shuffleButton);

    repeatSongButton = new QPushButton("Repeat Song: Off", controlBar);
    repeatSongButton->setCheckable(true);
    repeatSongButton->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(repeatSongButton);

    repeatListButton = new QPushButton("Repeat List: Off", controlBar);
    repeatListButton->setCheckable(true);
    repeatListButton->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(repeatListButton);

    volumeLabel = new QLabel("Volume:", controlBar);
    volumeLabel->setObjectName("controlMetaLabel");
    topRow->addWidget(volumeLabel);

    volumeSlider = new QSlider(Qt::Horizontal, controlBar);
    volumeSlider->setRange(0, 100);
    volumeSlider->setValue(80);
    volumeSlider->setFixedWidth(90);
    volumeSlider->setCursor(Qt::PointingHandCursor);
    topRow->addWidget(volumeSlider);

    outerLayout->addLayout(topRow);

    auto* bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(10);

    elapsedTimeLabel = new QLabel("00:00", controlBar);
    elapsedTimeLabel->setObjectName("controlMetaLabel");
    bottomRow->addWidget(elapsedTimeLabel);

    progressSlider = new QSlider(Qt::Horizontal, controlBar);
    progressSlider->setRange(0, 0);
    progressSlider->setCursor(Qt::PointingHandCursor);
    bottomRow->addWidget(progressSlider, 1);

    totalDurationLabel = new QLabel("00:00", controlBar);
    totalDurationLabel->setObjectName("controlMetaLabel");
    bottomRow->addWidget(totalDurationLabel);

    outerLayout->addLayout(bottomRow);

    mainLayout->addWidget(controlBar);
}

void HomePage::applyTooltips() {
    titleLabel->setToolTip("Music library organized by tracks, playlists, authors, albums, and stats");
    themeToggleButton->setToolTip("Switch between Dark and Light theme");
    loadFolderButton->setToolTip("Select a music folder to load into the library");
    searchInput->setToolTip("Search in current tab");
    sortComboBox->setToolTip("Choose the sorting field");
    sortDirectionButton->setToolTip("Toggle ascending / reverse order");
    songList->setToolTip("Available tracks - click an item to play");
    prevButton->setToolTip("Previous track");
    playPauseButton->setToolTip("Play or pause current track");
    nextButton->setToolTip("Next track");
    shuffleButton->setToolTip("Toggle shuffle mode");
    repeatSongButton->setToolTip("Repeat current song when it finishes");
    repeatListButton->setToolTip("Repeat current list/playlist from the beginning when it ends");
    progressSlider->setToolTip("Seek track position");
    volumeSlider->setToolTip("Volume");
}

void HomePage::applyStyles() {
    const bool isDark = (currentTheme == Theme::Dark);

    const QString bgMain       = isDark ? "#121212" : "#F5F5F7";
    const QString textMain     = isDark ? "#F3F4F6" : "#111827";
    const QString textMuted    = isDark ? "#9CA3AF" : "#6B7280";
    const QString linkColor    = isDark ? "#93C5FD" : "#2563EB";
    const QString surface      = isDark ? "#1E1E22" : "#FFFFFF";
    const QString border       = isDark ? "#2E2E36" : "#D1D5DB";

    const QString btnBg        = isDark ? "#26262C" : "#E5E7EB";
    const QString btnHover     = isDark ? "#383842" : "#F3F4F6";
    const QString btnPressed   = isDark ? "#454552" : "#D1D5DB";

    const QString itemHover    = isDark ? "#2A2A32" : "#ECEEF2";
    const QString itemSelected = isDark ? "#343440" : "#DCE3EC";

    const QColor qHover(itemHover);
    const QColor qSelected(itemSelected);
    const QColor qMain(textMain);
    const QColor qMuted(textMuted);
    const QColor qLink(linkColor);

    if (songDelegate != nullptr) {
        songDelegate->setThemeColors(qHover, qSelected, qMain, qMuted, qLink);
    }
    if (playlistsUi.songsDelegate != nullptr) {
        playlistsUi.songsDelegate->setThemeColors(qHover, qSelected, qMain, qMuted, qLink);
    }
    if (authorsUi.songsDelegate != nullptr) {
        authorsUi.songsDelegate->setThemeColors(qHover, qSelected, qMain, qMuted, qLink);
    }
    if (albumsUi.songsDelegate != nullptr) {
        albumsUi.songsDelegate->setThemeColors(qHover, qSelected, qMain, qMuted, qLink);
    }

    const QString qss = QString(R"(
        HomePage {
            background-color: %1;
        }
        QLabel {
            color: %2;
            font-size: 20px;
            font-weight: 600;
            background: transparent;
        }
        QLabel#currentTrackLabel {
            font-size: 13px;
            font-weight: 500;
        }
        QLabel#controlMetaLabel {
            color: %11;
            font-size: 12px;
            font-weight: 500;
        }
        QLabel#statCardLabel {
            background-color: %3;
            border: 1px solid %4;
            border-radius: 8px;
            padding: 10px 14px;
            font-size: 15px;
            font-weight: 600;
        }
        QLabel#statSectionLabel {
            font-size: 15px;
            font-weight: 600;
        }
        QFrame#controlBar {
            background-color: %7;
            border: 1px solid %4;
            border-radius: 10px;
        }
        QLineEdit, QComboBox {
            background-color: %7;
            color: %2;
            border: 1px solid %4;
            border-radius: 8px;
            padding: 7px 10px;
            font-size: 13px;
        }
        QLineEdit:focus, QComboBox:focus {
            border-color: %10;
        }
        QComboBox::drop-down {
            border: none;
            width: 20px;
        }
        QComboBox QAbstractItemView {
            background-color: %7;
            color: %2;
            border: 1px solid %4;
            selection-background-color: %9;
        }
        QPushButton {
            background-color: %3;
            color: %2;
            border: 1px solid %4;
            border-radius: 8px;
            padding: 8px 12px;
            font-size: 13px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: %5;
        }
        QPushButton:pressed, QPushButton:checked {
            background-color: %6;
        }
        QPushButton#playlistMoreButton {
            background-color: %3;
            color: %2;
            border: 1px solid %4;
            border-radius: 8px;
            padding: 8px 8px;
            font-size: 14px;
            font-weight: 600;
        }
        QPushButton#playlistMoreButton:hover {
            background-color: %5;
            border-color: %10;
        }
        QPushButton#playlistMoreButton:pressed {
            background-color: %6;
        }
        QProgressBar {
            background-color: %3;
            color: %2;
            border: 1px solid %4;
            border-radius: 6px;
            text-align: center;
            font-size: 12px;
        }
        QProgressBar::chunk {
            background-color: %9;
            border-radius: 5px;
        }
        QTabWidget, QTabWidget::tab-bar, QTabBar {
            background-color: %1;
            border: none;
        }
        QTabWidget::pane {
            background-color: %7;
            border: 1px solid %4;
            border-radius: 10px;
            padding: 8px;
            top: 0px;
        }
        QTabBar::tab {
            background-color: %3;
            color: %2;
            border: 1px solid %4;
            border-bottom: none;
            border-top-left-radius: 8px;
            border-top-right-radius: 8px;
            padding: 8px 14px;
            margin-right: 4px;
            margin-bottom: 0px;
            font-size: 13px;
            font-weight: 500;
        }
        QTabBar::tab:hover {
            background-color: %5;
        }
        QTabBar::tab:selected {
            background-color: %7;
        }
        QScrollArea {
            background-color: %7;
            border: none;
        }
        QScrollArea > QWidget > QWidget {
            background-color: %7;
        }
        QListWidget {
            background-color: %7;
            color: %2;
            border: none;
            border-radius: 8px;
            padding: 4px;
            font-size: 14px;
            outline: none;
        }
        QListWidget::item {
            border-radius: 6px;
            color: %2;
        }
        QListWidget::item:hover {
            background-color: %8;
        }
        QListWidget::item:selected {
            background-color: %9;
            color: %2;
        }
    )")
        .arg(bgMain, textMain, btnBg, border, btnHover, btnPressed, surface, itemHover, itemSelected, linkColor)
        .arg(textMuted);

    setStyleSheet(qss);
}

void HomePage::applyTheme(Theme theme) {
    currentTheme = theme;
    updateThemeButtonText();
    applyStyles();
}

void HomePage::refreshSongs(const std::vector<Song>& songs) {
    allLibrarySongs.clear();
    allLibrarySongs.reserve(songs.size());
    for (Song s : songs) {
        if (controller.isSongRemoved(s.getFilePath().generic_string())) {
            continue;
        }
        controller.applyStoredStateToSong(s);
        allLibrarySongs.push_back(std::move(s));
    }
    browseTabsDirty = true;
    rebuildFilteredSongs();
    if (tabWidget && tabWidget->currentWidget() != homeTab && tabWidget->currentWidget() != statsTab) {
        rebuildBrowseTabs();
    }
    if (playlistInDetail && !currentPlaylistKey.isEmpty()) {
        onPlaylistGroupSelected(currentPlaylistKey);
    }
    if (authorInDetail && !currentAuthorKey.isEmpty()) {
        onAuthorGroupSelected(currentAuthorKey);
    }
    if (albumInDetail && !currentAlbumKey.isEmpty()) {
        onAlbumGroupSelected(currentAlbumKey);
    }
}

void HomePage::refreshStatsView() {
    if (!statsTab) {
        return;
    }
    const QDate now = QDate::currentDate();
    statsTab->setStatsData(
        now.toString("yyyy-MM"),
        controller.getCurrentMonthMs(),
        now.toString("yyyy"),
        controller.getCurrentYearMs(),
        controller.getTopSongs(5),
        controller.getTopArtists(3)
    );
}

void HomePage::updateSortButtonText() {
    if (!sortDirectionButton) {
        return;
    }
    if (currentSortField == SortField::Duration) {
        sortDirectionButton->setText(sortDescending ? "Longest first" : "Shortest first");
    } else {
        sortDirectionButton->setText(sortDescending ? "Z -> A" : "A -> Z");
    }
}

void HomePage::syncListSelectionToCurrentTrack() {
    if (!songList) {
        return;
    }
    const std::optional<Song> cur = Player::getInstance().getCurrentSong();
    if (!cur.has_value()) {
        return;
    }
    const std::string curPath = cur->getFilePath().generic_string();
    for (int i = 0; i < static_cast<int>(visibleSongs.size()); ++i) {
        if (visibleSongs[static_cast<std::size_t>(i)].getFilePath().generic_string() == curPath) {
            songList->setCurrentRow(i);
            return;
        }
    }
}

QString HomePage::formatTimeMs(std::int64_t ms) {
    if (ms <= 0) {
        return "00:00";
    }
    const std::int64_t totalSeconds = ms / 1000;
    const std::int64_t minutes = totalSeconds / 60;
    const std::int64_t seconds = totalSeconds % 60;
    return QString("%1:%2")
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}

void HomePage::updateNowPlayingUI() {
    const bool playing = Player::getInstance().isPlayingState();
    if (playPauseButton) {
        playPauseButton->setText(playing ? "Pause" : "Play");
    }

    const std::optional<Song> cur = Player::getInstance().getCurrentSong();
    if (!cur.has_value()) {
        if (currentTrackLabel) {
            currentTrackLabel->setText("No track playing");
        }
        if (totalDurationLabel) {
            totalDurationLabel->setText("00:00");
        }
        syncSelectionToPlayingTrack();
        return;
    }

    if (currentTrackLabel) {
        const QString title = QString::fromStdString(cur->getTitle());
        const QString author = QString::fromStdString(cur->getAuthor());
        if (author.trimmed().isEmpty() || author == "undefined") {
            currentTrackLabel->setText(title);
        } else {
            currentTrackLabel->setText(QString("%1 - %2").arg(author, title));
        }
    }

    std::int64_t durMs = Player::getInstance().getDurationMs();
    if (durMs <= 0) {
        durMs = std::chrono::duration_cast<std::chrono::milliseconds>(cur->getDuration()).count();
    }
    if (totalDurationLabel) {
        totalDurationLabel->setText(formatTimeMs(durMs));
    }
    if (progressSlider && durMs > 0) {
        progressSlider->setRange(0, static_cast<int>(durMs));
    }

    syncSelectionToPlayingTrack();
}

QPixmap HomePage::loadPlaylistCover(const std::string& name,
                                  const std::vector<std::string>&,
                                  const std::unordered_map<std::string, const Song*>&) const {
    const auto customIt = playlistCoverByName.find(name);
    if (customIt != playlistCoverByName.end() && !customIt->second.empty()) {
        QPixmap customPm(QString::fromStdString(customIt->second));
        if (isValidImage(customPm)) {
            return customPm;
        }
    }
    return QPixmap();
}

void HomePage::rebuildGroupCards(GroupKind kind,
                                 GroupedTabUi& ui,
                                 const std::vector<GroupEntryData>& entries,
                                 const QString& filter) {
    if (!ui.groupsLayout || !ui.groupsContainer) {
        return;
    }

    clearLayoutWidgets(ui.groupsLayout);

    int addedCount = 0;
    for (const GroupEntryData& entry : entries) {
        if (!filter.isEmpty() &&
            !entry.displayText.contains(filter, Qt::CaseInsensitive) &&
            !entry.filterKey.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }

        auto* rowFrame = new QFrame(ui.groupsContainer);
        auto* rowLayout = new QHBoxLayout(rowFrame);
        rowLayout->setContentsMargins(4, 2, 4, 2);
        rowLayout->setSpacing(6);

        const QString label = (kind == GroupKind::Playlists)
            ? QString("%1  •  %2").arg(entry.displayText).arg(formatTotalDuration(entry.totalDurationMs))
            : entry.displayText;

        auto* openBtn = new QPushButton(label, rowFrame);
        openBtn->setCursor(Qt::PointingHandCursor);
        if (isValidImage(entry.cover)) {
            openBtn->setIcon(QIcon(entry.cover.scaled(28, 28, Qt::KeepAspectRatioByExpanding, Qt::FastTransformation)));
            openBtn->setIconSize(QSize(28, 28));
        }

        const QString key = entry.filterKey;
        connect(openBtn, &QPushButton::clicked, this, [this, kind, key]() {
            if (kind == GroupKind::Playlists) {
                onPlaylistGroupSelected(key);
            } else if (kind == GroupKind::Authors) {
                onAuthorGroupSelected(key);
            } else {
                onAlbumGroupSelected(key);
            }
        });

        rowLayout->addWidget(openBtn, 1);

        if (kind == GroupKind::Playlists) {
            auto* moreBtn = new QPushButton("⋮", rowFrame);
            moreBtn->setObjectName("playlistMoreButton");
            moreBtn->setCursor(Qt::PointingHandCursor);
            moreBtn->setToolTip("Playlist options");
            moreBtn->setFixedWidth(40);
            connect(moreBtn, &QPushButton::clicked, this, [this, key]() {
                onPlaylistMoreRequested(key, QCursor::pos());
            });
            rowLayout->addWidget(moreBtn);
        }

        ui.groupsLayout->addWidget(rowFrame);
        ++addedCount;
    }

    if (addedCount == 0) {
        auto* emptyLbl = new QLabel(
            filter.isEmpty() ? "No items found." : "No matching items.",
            ui.groupsContainer
        );
        emptyLbl->setObjectName("controlMetaLabel");
        emptyLbl->setContentsMargins(8, 8, 8, 8);
        ui.groupsLayout->addWidget(emptyLbl);
    }

    ui.groupsLayout->addStretch(1);
}

void HomePage::rebuildGroupSongsForKind(GroupKind kind) {
    GroupedTabUi* ui = nullptr;
    std::vector<Song>* rawSongs = nullptr;
    std::vector<Song>* displayedSongs = nullptr;
    QString key;

    if (kind == GroupKind::Playlists) {
        ui = &playlistsUi;
        rawSongs = &rawPlaylistGroupSongs;
        displayedSongs = &playlistGroupSongs;
        key = currentPlaylistKey;
    } else if (kind == GroupKind::Authors) {
        ui = &authorsUi;
        rawSongs = &rawAuthorGroupSongs;
        displayedSongs = &authorGroupSongs;
        key = currentAuthorKey;
    } else {
        ui = &albumsUi;
        rawSongs = &rawAlbumGroupSongs;
        displayedSongs = &albumGroupSongs;
        key = currentAlbumKey;
    }

    if (!ui || !ui->songsList || !rawSongs || !displayedSongs) {
        return;
    }

    const QString filter = groupSearchByCompositeKey[groupPrefixKey(kind, key).toStdString()].trimmed();
    const GroupSortState st = getGroupSortState(kind, key);

    std::vector<Song> filtered;
    filtered.reserve(rawSongs->size());
    for (const Song& s : *rawSongs) {
        if (!filter.isEmpty()) {
            const QString qTitle = QString::fromStdString(s.getTitle());
            const QString qAuthor = QString::fromStdString(s.getAuthor());
            const QString qAlbum = QString::fromStdString(s.getAlbum());
            if (!qTitle.contains(filter, Qt::CaseInsensitive) &&
                !qAuthor.contains(filter, Qt::CaseInsensitive) &&
                !qAlbum.contains(filter, Qt::CaseInsensitive)) {
                continue;
            }
        }
        filtered.push_back(s);
    }

    std::stable_sort(filtered.begin(), filtered.end(), [st](const Song& a, const Song& b) {
        bool lessThan = false;
        switch (st.field) {
            case SortField::Title:
                lessThan = QString::localeAwareCompare(QString::fromStdString(a.getTitle()), QString::fromStdString(b.getTitle())) < 0;
                break;
            case SortField::Author: {
                const int cmp = QString::localeAwareCompare(QString::fromStdString(a.getAuthor()), QString::fromStdString(b.getAuthor()));
                lessThan = (cmp != 0) ? (cmp < 0) : (QString::localeAwareCompare(QString::fromStdString(a.getTitle()), QString::fromStdString(b.getTitle())) < 0);
                break;
            }
            case SortField::Album: {
                const int cmp = QString::localeAwareCompare(QString::fromStdString(a.getAlbum()), QString::fromStdString(b.getAlbum()));
                lessThan = (cmp != 0) ? (cmp < 0) : (QString::localeAwareCompare(QString::fromStdString(a.getTitle()), QString::fromStdString(b.getTitle())) < 0);
                break;
            }
            case SortField::Duration:
                lessThan = a.getDuration() < b.getDuration();
                break;
        }
        return st.descending ? !lessThan : lessThan;
    });

    *displayedSongs = std::move(filtered);

    ui->songsList->setUpdatesEnabled(false);
    ui->songsList->clear();
    for (std::size_t i = 0; i < displayedSongs->size(); ++i) {
        auto* item = new QListWidgetItem(ui->songsList);
        item->setSizeHint(QSize(0, 72));
    }
    if (ui->songsDelegate) {
        ui->songsDelegate->setSongs(*displayedSongs);
    }
    ui->songsList->setUpdatesEnabled(true);
    ui->songsList->viewport()->update();

    syncSelectionToPlayingTrack();
}

void HomePage::openGroupDetail(GroupKind kind, const QString& key, const QString& titleText,
                               const std::vector<Song>& matching, std::int64_t totalMs) {
    GroupedTabUi* ui = nullptr;
    if (kind == GroupKind::Playlists) {
        playlistInDetail = true;
        currentPlaylistKey = key;
        rawPlaylistGroupSongs = matching;
        ui = &playlistsUi;
        if (ui->createPlaylistButton) ui->createPlaylistButton->hide();
        if (ui->addSongsButton) ui->addSongsButton->show();
        if (ui->importFolderButton) ui->importFolderButton->show();
    } else if (kind == GroupKind::Authors) {
        authorInDetail = true;
        currentAuthorKey = key;
        rawAuthorGroupSongs = matching;
        ui = &authorsUi;
    } else {
        albumInDetail = true;
        currentAlbumKey = key;
        rawAlbumGroupSongs = matching;
        ui = &albumsUi;
    }

    if (!ui) {
        return;
    }
    if (ui->titleLabel) ui->titleLabel->setText(titleText);
    if (ui->durationLabel) {
        ui->durationLabel->setText(QString("Total: %1").arg(formatTotalDuration(totalMs)));
        ui->durationLabel->show();
    }
    if (ui->backButton) ui->backButton->show();
    if (ui->localSearchInput) ui->localSearchInput->show();
    if (ui->localSortComboBox) ui->localSortComboBox->show();
    if (ui->localSortDirButton) ui->localSortDirButton->show();
    if (ui->groupsScrollArea) ui->groupsScrollArea->hide();
    if (ui->songsList) ui->songsList->show();

    syncGroupDetailControls(kind, key);
    rebuildGroupSongsForKind(kind);
}

void HomePage::clearGroupView(GroupKind kind) {
    const QString filter = searchInput ? searchInput->text().trimmed() : QString();
    GroupedTabUi* ui = nullptr;
    if (kind == GroupKind::Playlists) {
        playlistInDetail = false;
        currentPlaylistKey.clear();
        rawPlaylistGroupSongs.clear();
        playlistGroupSongs.clear();
        ui = &playlistsUi;
        if (ui->titleLabel) ui->titleLabel->setText("Playlists");
        if (ui->addSongsButton) ui->addSongsButton->hide();
        if (ui->importFolderButton) ui->importFolderButton->hide();
        if (ui->createPlaylistButton) ui->createPlaylistButton->show();
        rebuildGroupCards(GroupKind::Playlists, *ui, playlistEntries, filter);
    } else if (kind == GroupKind::Authors) {
        authorInDetail = false;
        currentAuthorKey.clear();
        rawAuthorGroupSongs.clear();
        authorGroupSongs.clear();
        ui = &authorsUi;
        if (ui->titleLabel) ui->titleLabel->setText("Authors");
        rebuildGroupCards(GroupKind::Authors, *ui, authorEntries, filter);
    } else {
        albumInDetail = false;
        currentAlbumKey.clear();
        rawAlbumGroupSongs.clear();
        albumGroupSongs.clear();
        ui = &albumsUi;
        if (ui->titleLabel) ui->titleLabel->setText("Albums");
        rebuildGroupCards(GroupKind::Albums, *ui, albumEntries, filter);
    }

    if (!ui) {
        return;
    }
    if (ui->durationLabel) ui->durationLabel->hide();
    if (ui->backButton) ui->backButton->hide();
    if (ui->localSearchInput) ui->localSearchInput->hide();
    if (ui->localSortComboBox) ui->localSortComboBox->hide();
    if (ui->localSortDirButton) ui->localSortDirButton->hide();
    if (ui->songsList) ui->songsList->hide();
    if (ui->groupsScrollArea) ui->groupsScrollArea->show();
}

void HomePage::rebuildBrowseTabs() {
    if (allLibrarySongs.empty() && controller.getSongCount() > 0) {
        allLibrarySongs = controller.getAllSongs();
    }

    std::unordered_map<std::string, std::pair<int, std::int64_t>> authorStats;
    std::unordered_map<std::string, std::pair<int, std::int64_t>> albumStats;
    std::unordered_map<std::string, const Song*> songByPath;
    authorStats.reserve(256);
    albumStats.reserve(256);
    songByPath.reserve(allLibrarySongs.size());

    for (const Song& s : allLibrarySongs) {
        songByPath[s.getFilePath().generic_string()] = &s;
        const std::int64_t durMs = std::chrono::duration_cast<std::chrono::milliseconds>(s.getDuration()).count();

        const QString qAuthor = QString::fromStdString(s.getAuthor()).trimmed();
        if (!qAuthor.isEmpty() && qAuthor.compare("undefined", Qt::CaseInsensitive) != 0) {
            const std::string key = qAuthor.toStdString();
            auto& st = authorStats[key];
            st.first += 1;
            st.second += durMs;
        }

        const QString qAlbum = QString::fromStdString(s.getAlbum()).trimmed();
        if (!qAlbum.isEmpty() && qAlbum.compare("undefined", Qt::CaseInsensitive) != 0) {
            const std::string key = qAlbum.toStdString();
            auto& st = albumStats[key];
            st.first += 1;
            st.second += durMs;
        }
    }

    const std::vector<std::string> plNames = controller.listPlaylists();
    playlistEntries.clear();
    playlistEntries.reserve(plNames.size());
    for (const std::string& name : plNames) {
        const std::vector<std::string> tracks = controller.getPlaylistTracks(name);
        const int trackCount = static_cast<int>(tracks.size());
        std::int64_t totalMs = 0;
        for (const std::string& tp : tracks) {
            const auto it = songByPath.find(std::filesystem::path(tp).generic_string());
            if (it != songByPath.end()) {
                totalMs += std::chrono::duration_cast<std::chrono::milliseconds>(it->second->getDuration()).count();
            }
        }
        const QString qName = QString::fromStdString(name);
        playlistEntries.push_back(GroupEntryData{
            QString("%1 (%2 tracks)").arg(qName).arg(trackCount),
            qName,
            loadPlaylistCover(name, tracks, songByPath),
            totalMs,
            trackCount
        });
    }

    authorEntries.clear();
    authorEntries.reserve(authorStats.size());
    for (const auto& [author, st] : authorStats) {
        const QString qAuthor = QString::fromStdString(author);
        authorEntries.push_back(GroupEntryData{
            QString("%1 - %2 tracks").arg(qAuthor).arg(st.first),
            qAuthor,
            QPixmap(),
            st.second,
            st.first
        });
    }

    albumEntries.clear();
    albumEntries.reserve(albumStats.size());
    for (const auto& [album, st] : albumStats) {
        const QString qAlbum = QString::fromStdString(album);
        albumEntries.push_back(GroupEntryData{
            QString("%1 - %2 tracks").arg(qAlbum).arg(st.first),
            qAlbum,
            QPixmap(),
            st.second,
            st.first
        });
    }

    const QString filter = searchInput ? searchInput->text().trimmed() : QString();
    if (!playlistInDetail) {
        rebuildGroupCards(GroupKind::Playlists, playlistsUi, playlistEntries, filter);
    } else if (!currentPlaylistKey.isEmpty()) {
        for (const GroupEntryData& e : playlistEntries) {
            if (e.filterKey == currentPlaylistKey && playlistsUi.durationLabel) {
                playlistsUi.durationLabel->setText(QString("Total: %1").arg(formatTotalDuration(e.totalDurationMs)));
                break;
            }
        }
    }

    if (!authorInDetail) {
        rebuildGroupCards(GroupKind::Authors, authorsUi, authorEntries, filter);
    }
    if (!albumInDetail) {
        rebuildGroupCards(GroupKind::Albums, albumsUi, albumEntries, filter);
    }

    browseTabsDirty = false;
}

int HomePage::mapVisibleRowToControllerIndex(int visibleRow) const {
    if (visibleRow < 0 || visibleRow >= static_cast<int>(visibleIndices.size())) {
        return -1;
    }
    return visibleIndices[static_cast<std::size_t>(visibleRow)];
}

void HomePage::showLyricsDialog(const Song& song) {
    const QString lyricsText = QString::fromStdString(song.getLyrics());
    if (lyricsText.trimmed().isEmpty()) {
        return;
    }

    const QString title = QString::fromStdString(song.getTitle());
    const QString author = QString::fromStdString(song.getAuthor());

    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(
        author.trimmed().isEmpty() || author == "undefined"
            ? QString("Lyrics - %1").arg(title)
            : QString("Lyrics - %1 - %2").arg(author, title)
    );
    dialog->resize(520, 600);

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    auto* header = new QLabel(
        author.trimmed().isEmpty() || author == "undefined"
            ? title
            : QString("%1 - %2").arg(title, author),
        dialog
    );
    layout->addWidget(header);

    auto* viewer = new QPlainTextEdit(dialog);
    viewer->setReadOnly(true);
    viewer->setPlainText(lyricsText);
    layout->addWidget(viewer, 1);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* closeBtn = new QPushButton("Close", dialog);
    closeBtn->setCursor(Qt::PointingHandCursor);
    connect(closeBtn, &QPushButton::clicked, dialog, &QDialog::accept);
    btnRow->addWidget(closeBtn);
    layout->addLayout(btnRow);

    dialog->show();
}

void HomePage::showEditSongDialogForSong(const Song& targetSong) {
    QDialog dialog(this);
    dialog.setWindowTitle("Edit song");
    dialog.resize(420, 320);

    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout();

    auto* titleEdit = new QLineEdit(QString::fromStdString(targetSong.getTitle()), &dialog);
    auto* authorEdit = new QLineEdit(QString::fromStdString(targetSong.getAuthor()), &dialog);
    auto* albumEdit = new QLineEdit(QString::fromStdString(targetSong.getAlbum()), &dialog);
    auto* coverPathEdit = new QLineEdit(&dialog);
    coverPathEdit->setPlaceholderText("Optional cover image path (.jpg / .png)");

    auto* coverRow = new QHBoxLayout();
    coverRow->addWidget(coverPathEdit, 1);
    auto* browseCoverBtn = new QPushButton("Browse", &dialog);
    connect(browseCoverBtn, &QPushButton::clicked, &dialog, [coverPathEdit, &dialog]() {
        const QString img = QFileDialog::getOpenFileName(
            &dialog,
            "Select cover image",
            QString(),
            "Images (*.png *.jpg *.jpeg *.webp)"
        );
        if (!img.isEmpty()) {
            coverPathEdit->setText(img);
        }
    });
    coverRow->addWidget(browseCoverBtn);

    auto* lyricsEdit = new QPlainTextEdit(QString::fromStdString(targetSong.getLyrics()), &dialog);

    form->addRow("Title:", titleEdit);
    form->addRow("Author:", authorEdit);
    form->addRow("Album:", albumEdit);
    form->addRow("Cover:", coverRow);
    form->addRow("Lyrics:", lyricsEdit);
    layout->addLayout(form, 1);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* saveBtn = new QPushButton("Save", &dialog);
    auto* cancelBtn = new QPushButton("Cancel", &dialog);
    connect(saveBtn, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, &dialog, &QDialog::reject);
    btnRow->addWidget(saveBtn);
    btnRow->addWidget(cancelBtn);
    layout->addLayout(btnRow);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const std::string targetPath = targetSong.getFilePath().generic_string();
    controller.updateSongMetadata(
        targetPath,
        titleEdit->text().trimmed().toStdString(),
        authorEdit->text().trimmed().toStdString(),
        albumEdit->text().trimmed().toStdString(),
        coverPathEdit->text().trimmed().toStdString(),
        lyricsEdit->toPlainText().toStdString()
    );

    for (Song& s : allLibrarySongs) {
        if (s.getFilePath().generic_string() == targetPath) {
            controller.applyStoredStateToSong(s);
        }
    }

    browseTabsDirty = true;
    rebuildFilteredSongs();
    rebuildBrowseTabs();
    if (playlistInDetail && !currentPlaylistKey.isEmpty()) {
        onPlaylistGroupSelected(currentPlaylistKey);
    }
    if (authorInDetail && !currentAuthorKey.isEmpty()) {
        onAuthorGroupSelected(currentAuthorKey);
    }
    if (albumInDetail && !currentAlbumKey.isEmpty()) {
        onAlbumGroupSelected(currentAlbumKey);
    }
    updateNowPlayingUI();
}

void HomePage::openSongContextMenu(const Song& targetSong, const QPoint& globalPos) {
    const std::string targetPath = targetSong.getFilePath().generic_string();
    const QString songTitle = QString::fromStdString(targetSong.getTitle());

    const bool isDark = (currentTheme == Theme::Dark);
    const QString menuBg = isDark ? "#222228" : "#FFFFFF";
    const QString menuFg = isDark ? "#F3F4F6" : "#111827";
    const QString border = isDark ? "#34343E" : "#D1D5DB";
    const QString hoverBg = isDark ? "#32323D" : "#EEF2FF";
    const QString dangerFg = isDark ? "#F87171" : "#DC2626";

    QMenu menu(this);
    menu.setWindowFlags(menu.windowFlags() | Qt::NoDropShadowWindowHint);
    menu.setStyleSheet(QString(R"(
        QMenu {
            background-color: %1;
            color: %2;
            border: 1px solid %3;
            border-radius: 10px;
            padding: 6px;
            font-size: 13px;
        }
        QMenu::item {
            padding: 8px 14px;
            border-radius: 6px;
            margin: 1px 0px;
        }
        QMenu::item:selected {
            background-color: %4;
            color: %2;
        }
        QMenu::separator {
            height: 1px;
            background: %3;
            margin: 4px 8px;
        }
    )").arg(menuBg, menuFg, border, hoverBg));

    QAction* editAction = menu.addAction("✎  Edit metadata");

    QMenu* addToPlaylistMenu = nullptr;
    const std::vector<std::string> playlists = controller.listPlaylists();
    if (!playlists.empty()) {
        addToPlaylistMenu = menu.addMenu("＋  Add to playlist");
        addToPlaylistMenu->setStyleSheet(menu.styleSheet());
        for (const std::string& pl : playlists) {
            QAction* act = addToPlaylistMenu->addAction(QString::fromStdString(pl));
            connect(act, &QAction::triggered, this, [this, pl, targetPath]() {
                controller.addTrackToPlaylist(pl, targetPath);
                browseTabsDirty = true;
                rebuildBrowseTabs();
                if (playlistInDetail && currentPlaylistKey == QString::fromStdString(pl)) {
                    onPlaylistGroupSelected(QString::fromStdString(pl));
                }
            });
        }
    }

    QAction* removeFromPlaylistAction = nullptr;
    if (tabWidget && tabWidget->currentWidget() == playlistsUi.root &&
        playlistInDetail && !currentPlaylistKey.isEmpty()) {
        removeFromPlaylistAction = menu.addAction("−  Remove from playlist");
    }

    menu.addSeparator();
    QAction* removeAction = menu.addAction("✕  Remove from library");

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) {
        return;
    }

    if (chosen == editAction) {
        showEditSongDialogForSong(targetSong);
    } else if (removeFromPlaylistAction && chosen == removeFromPlaylistAction) {
        const QString plKey = currentPlaylistKey;
        controller.removeTrackFromPlaylist(plKey.toStdString(), targetPath);
        browseTabsDirty = true;
        rebuildBrowseTabs();
        onPlaylistGroupSelected(plKey);
    } else if (chosen == removeAction) {
        QMessageBox confirmBox(this);
        confirmBox.setWindowTitle("Remove song");
        confirmBox.setIcon(QMessageBox::Warning);
        confirmBox.setText(QString("Remove \"%1\" from the library?").arg(songTitle));
        confirmBox.setInformativeText("This action is irreversible and will remove the track from your library view.");
        confirmBox.setStandardButtons(QMessageBox::Cancel | QMessageBox::Yes);
        confirmBox.setDefaultButton(QMessageBox::Cancel);

        if (QPushButton* yesBtn = qobject_cast<QPushButton*>(confirmBox.button(QMessageBox::Yes))) {
            yesBtn->setText("Remove");
            yesBtn->setStyleSheet(QString("color: %1; font-weight: 600;").arg(dangerFg));
        }

        if (confirmBox.exec() == QMessageBox::Yes) {
            controller.removeSongFromLibrary(targetPath);
            allLibrarySongs.erase(
                std::remove_if(allLibrarySongs.begin(), allLibrarySongs.end(),
                               [&targetPath](const Song& s) {
                                   return s.getFilePath().generic_string() == targetPath;
                               }),
                allLibrarySongs.end()
            );
            browseTabsDirty = true;
            rebuildFilteredSongs();
            rebuildBrowseTabs();
            if (playlistInDetail && !currentPlaylistKey.isEmpty()) {
                onPlaylistGroupSelected(currentPlaylistKey);
            }
            if (authorInDetail && !currentAuthorKey.isEmpty()) {
                onAuthorGroupSelected(currentAuthorKey);
            }
            if (albumInDetail && !currentAlbumKey.isEmpty()) {
                onAlbumGroupSelected(currentAlbumKey);
            }
        }
    }
}

void HomePage::rebuildFilteredSongs() {
    const QString query = (searchInput && tabWidget && tabWidget->currentWidget() == homeTab)
        ? searchInput->text().trimmed()
        : QString();

    visibleIndices.clear();
    visibleIndices.reserve(allLibrarySongs.size());

    for (int i = 0; i < static_cast<int>(allLibrarySongs.size()); ++i) {
        const Song& s = allLibrarySongs[static_cast<std::size_t>(i)];

        if (!query.isEmpty()) {
            const QString qTitle  = QString::fromStdString(s.getTitle());
            const QString qAuthor = QString::fromStdString(s.getAuthor());
            const QString qAlbum  = QString::fromStdString(s.getAlbum());

            const bool matches =
                qTitle.contains(query, Qt::CaseInsensitive) ||
                qAuthor.contains(query, Qt::CaseInsensitive) ||
                qAlbum.contains(query, Qt::CaseInsensitive);

            if (!matches) {
                continue;
            }
        }

        visibleIndices.push_back(i);
    }

    std::stable_sort(visibleIndices.begin(), visibleIndices.end(), [this](int idxA, int idxB) {
        const Song& a = allLibrarySongs[static_cast<std::size_t>(idxA)];
        const Song& b = allLibrarySongs[static_cast<std::size_t>(idxB)];

        bool lessThan = false;
        switch (currentSortField) {
            case SortField::Title: {
                const QString qa = QString::fromStdString(a.getTitle());
                const QString qb = QString::fromStdString(b.getTitle());
                lessThan = QString::localeAwareCompare(qa, qb) < 0;
                break;
            }
            case SortField::Author: {
                const QString qa = QString::fromStdString(a.getAuthor());
                const QString qb = QString::fromStdString(b.getAuthor());
                const int cmp = QString::localeAwareCompare(qa, qb);
                lessThan = (cmp != 0)
                    ? (cmp < 0)
                    : (QString::localeAwareCompare(QString::fromStdString(a.getTitle()),
                                                    QString::fromStdString(b.getTitle())) < 0);
                break;
            }
            case SortField::Album: {
                const QString qa = QString::fromStdString(a.getAlbum());
                const QString qb = QString::fromStdString(b.getAlbum());
                const int cmp = QString::localeAwareCompare(qa, qb);
                lessThan = (cmp != 0)
                    ? (cmp < 0)
                    : (QString::localeAwareCompare(QString::fromStdString(a.getTitle()),
                                                    QString::fromStdString(b.getTitle())) < 0);
                break;
            }
            case SortField::Duration: {
                lessThan = a.getDuration() < b.getDuration();
                break;
            }
        }

        return sortDescending ? !lessThan : lessThan;
    });

    visibleSongs.clear();
    visibleSongs.reserve(visibleIndices.size());
    for (int realIdx : visibleIndices) {
        visibleSongs.push_back(allLibrarySongs[static_cast<std::size_t>(realIdx)]);
    }

    if (tabWidget && tabWidget->currentWidget() == homeTab) {
        Player::getInstance().setPlaylist(visibleSongs);
    }

    songList->setUpdatesEnabled(false);
    songList->clear();

    for (std::size_t i = 0; i < visibleSongs.size(); ++i) {
        auto* item = new QListWidgetItem(songList);
        item->setSizeHint(QSize(0, 72));
    }

    if (songDelegate != nullptr) {
        songDelegate->setSongs(visibleSongs);
    }

    songList->setUpdatesEnabled(true);
    syncListSelectionToCurrentTrack();
    songList->viewport()->update();
}

void HomePage::startInitialLibraryLoad() {
    const std::vector<std::string> files =
        LibraryLoader::getInstance().findAudioFilesAutomatically();
    loadLibraryFromFiles(files, false);
}

void HomePage::loadLibraryFromFiles(const std::vector<std::string>& files, bool mergeIntoExisting) {
    if (!mergeIntoExisting) {
        songList->clear();
        allLibrarySongs.clear();
    }

    if (files.empty()) {
        loadingProgressBar->hide();
        browseTabsDirty = true;
        if (tabWidget && tabWidget->currentWidget() != homeTab && tabWidget->currentWidget() != statsTab) {
            rebuildBrowseTabs();
        }
        return;
    }

    const int total = static_cast<int>(files.size());
    loadingProgressBar->setRange(0, total);
    loadingProgressBar->setValue(0);
    loadingProgressBar->show();
    loadFolderButton->setEnabled(false);
    songList->setUpdatesEnabled(false);

    std::vector<Song> rawLoaded;
    if (mergeIntoExisting) {
        rawLoaded = controller.getAllSongs();
    }
    rawLoaded.reserve(rawLoaded.size() + files.size());

    for (int i = 0; i < total; ++i) {
        const std::vector<std::string> singleFile = {files[i]};
        std::vector<Song> batch = LibraryLoader::getInstance().loadSongsFromFiles(singleFile, false);
        for (Song& song : batch) {
            rawLoaded.push_back(std::move(song));
        }

        if ((i + 1) % 50 == 0 || (i + 1) == total) {
            loadingProgressBar->setValue(i + 1);
            QApplication::processEvents();
        }
    }

    LibraryLoader::getInstance().saveCache();
    controller.setSongs(rawLoaded);
    allLibrarySongs = controller.getAllSongs();

    browseTabsDirty = true;
    rebuildFilteredSongs();
    if (tabWidget && tabWidget->currentWidget() != homeTab && tabWidget->currentWidget() != statsTab) {
        rebuildBrowseTabs();
    }

    songList->setUpdatesEnabled(true);
    loadFolderButton->setEnabled(true);
    loadingProgressBar->hide();
    songList->viewport()->update();
}

void HomePage::onLoadFolderClicked() {
    const QString folder = QFileDialog::getExistingDirectory(
        this,
        "Select music folder",
        QString(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );

    if (folder.isEmpty()) {
        return;
    }

    const std::vector<std::string> files =
        LibraryLoader::getInstance().findAudioFilesInFolder(folder.toStdString());
    loadLibraryFromFiles(files, false);
}

void HomePage::onSongItemClicked(QListWidgetItem* item) {
    const int row = item ? songList->row(item) : songList->currentRow();
    if (row < 0 || row >= static_cast<int>(visibleSongs.size())) {
        return;
    }

    lastReportedPosMs = 0;
    Player::getInstance().setPlaylist(visibleSongs);
    songList->setCurrentRow(row);
    Player::getInstance().playAt(row);
    updateNowPlayingUI();
}

void HomePage::onMoreOptionsClicked(int visibleRow, const QPoint& globalPos) {
    if (visibleRow < 0 || visibleRow >= static_cast<int>(visibleSongs.size())) {
        return;
    }
    openSongContextMenu(visibleSongs[static_cast<std::size_t>(visibleRow)], globalPos);
}

void HomePage::renamePlaylist(const std::string& oldName, const std::string& newName) {
    if (oldName.empty() || newName.empty() || oldName == newName) {
        return;
    }
    const std::vector<std::string> tracks = controller.getPlaylistTracks(oldName);
    if (!controller.createPlaylist(newName)) {
        return;
    }
    for (const std::string& t : tracks) {
        controller.addTrackToPlaylist(newName, t);
    }
    const auto covIt = playlistCoverByName.find(oldName);
    if (covIt != playlistCoverByName.end()) {
        playlistCoverByName[newName] = covIt->second;
        playlistCoverByName.erase(covIt);
    }
    const std::string oldSortKey = groupPrefixKey(GroupKind::Playlists, QString::fromStdString(oldName)).toStdString();
    const auto sortIt = groupSortByCompositeKey.find(oldSortKey);
    if (sortIt != groupSortByCompositeKey.end()) {
        setGroupSortState(GroupKind::Playlists, QString::fromStdString(newName), sortIt->second.field, sortIt->second.descending);
        groupSortByCompositeKey.erase(sortIt);
    }
    const std::string oldSearchKey = oldSortKey;
    const auto searchIt = groupSearchByCompositeKey.find(oldSearchKey);
    if (searchIt != groupSearchByCompositeKey.end()) {
        groupSearchByCompositeKey[groupPrefixKey(GroupKind::Playlists, QString::fromStdString(newName)).toStdString()] = searchIt->second;
        groupSearchByCompositeKey.erase(searchIt);
    }
    deletePlaylistOnly(oldName);
}

void HomePage::deletePlaylistOnly(const std::string& name) {
    PlaylistManager pm;
    const std::filesystem::path folder = pm.getPlaylistsFolder();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".playlist" &&
            entry.path().stem().string() == name) {
            std::filesystem::remove(entry.path(), ec);
            break;
        }
    }
}

void HomePage::onPlaylistMoreRequested(const QString& playlistName, const QPoint& globalPos) {
    const std::string plName = playlistName.toStdString();

    QMenu menu(this);
    QAction* renameAct = menu.addAction("✎  Rename playlist");
    QAction* coverAct  = menu.addAction("🖼  Change cover");
    menu.addSeparator();
    QAction* deleteAct = menu.addAction("✕  Delete playlist");

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) {
        return;
    }

    if (chosen == renameAct) {
        bool ok = false;
        const QString nextName = QInputDialog::getText(
            this,
            "Rename playlist",
            "New name:",
            QLineEdit::Normal,
            playlistName,
            &ok
        );
        if (ok && !nextName.trimmed().isEmpty()) {
            const QString trimmedNext = nextName.trimmed();
            const std::vector<std::string> existing = controller.listPlaylists();
            const bool duplicate = std::any_of(
                existing.begin(),
                existing.end(),
                [&trimmedNext, &playlistName](const std::string& pl) {
                    const QString qPl = QString::fromStdString(pl).trimmed();
                    return qPl.compare(playlistName.trimmed(), Qt::CaseInsensitive) != 0 &&
                           qPl.compare(trimmedNext, Qt::CaseInsensitive) == 0;
                }
            );
            if (duplicate) {
                QMessageBox::warning(
                    this,
                    "Duplicate playlist",
                    QString("A playlist named \"%1\" already exists.").arg(trimmedNext)
                );
                return;
            }
            renamePlaylist(plName, trimmedNext.toStdString());
            if (playlistInDetail && currentPlaylistKey == playlistName) {
                currentPlaylistKey = trimmedNext;
                if (playlistsUi.titleLabel) {
                    playlistsUi.titleLabel->setText(QString("Playlist: %1").arg(trimmedNext));
                }
                syncGroupDetailControls(GroupKind::Playlists, trimmedNext);
            }
            browseTabsDirty = true;
            rebuildBrowseTabs();
        }
    } else if (chosen == coverAct) {
        const QString img = QFileDialog::getOpenFileName(
            this,
            "Select playlist cover",
            QString(),
            "Images (*.png *.jpg *.jpeg *.webp)"
        );
        if (!img.isEmpty()) {
            playlistCoverByName[plName] = img.toStdString();
            browseTabsDirty = true;
            rebuildBrowseTabs();
        }
    } else if (chosen == deleteAct) {
        QMessageBox box(this);
        box.setWindowTitle("Delete playlist");
        box.setIcon(QMessageBox::Question);
        box.setText(QString("Delete playlist \"%1\"?").arg(playlistName));
        box.setInformativeText("Only the playlist is removed; your music files on the device will not be deleted.");
        box.setStandardButtons(QMessageBox::Cancel | QMessageBox::Yes);
        box.setDefaultButton(QMessageBox::Cancel);
        if (box.exec() == QMessageBox::Yes) {
            deletePlaylistOnly(plName);
            if (playlistInDetail && currentPlaylistKey == playlistName) {
                clearGroupView(GroupKind::Playlists);
            }
            browseTabsDirty = true;
            rebuildBrowseTabs();
        }
    }
}

void HomePage::onPlaylistGroupSelected(const QString& playlistName) {
    const std::string plName = playlistName.toStdString();
    const std::vector<std::string> trackPaths = controller.getPlaylistTracks(plName);

    std::set<std::string> allowed;
    for (const std::string& p : trackPaths) {
        allowed.insert(std::filesystem::path(p).generic_string());
    }

    std::vector<Song> matching;
    std::int64_t totalMs = 0;
    for (const Song& s : allLibrarySongs) {
        if (allowed.count(s.getFilePath().generic_string()) > 0) {
            matching.push_back(s);
            totalMs += std::chrono::duration_cast<std::chrono::milliseconds>(s.getDuration()).count();
        }
    }

    openGroupDetail(GroupKind::Playlists, playlistName, QString("Playlist: %1").arg(playlistName), matching, totalMs);
}

void HomePage::onAuthorGroupSelected(const QString& authorName) {
    const std::string target = authorName.toStdString();
    std::vector<Song> matching;
    std::int64_t totalMs = 0;
    for (const Song& s : allLibrarySongs) {
        if (QString::fromStdString(s.getAuthor()).trimmed().toStdString() == target) {
            matching.push_back(s);
            totalMs += std::chrono::duration_cast<std::chrono::milliseconds>(s.getDuration()).count();
        }
    }
    openGroupDetail(GroupKind::Authors, authorName, QString("Author: %1").arg(authorName), matching, totalMs);
}

void HomePage::onAlbumGroupSelected(const QString& albumName) {
    const std::string target = albumName.toStdString();
    std::vector<Song> matching;
    std::int64_t totalMs = 0;
    for (const Song& s : allLibrarySongs) {
        if (QString::fromStdString(s.getAlbum()).trimmed().toStdString() == target) {
            matching.push_back(s);
            totalMs += std::chrono::duration_cast<std::chrono::milliseconds>(s.getDuration()).count();
        }
    }
    openGroupDetail(GroupKind::Albums, albumName, QString("Album: %1").arg(albumName), matching, totalMs);
}

void HomePage::onCreatePlaylistRequested() {
    bool ok = false;
    const QString rawName = QInputDialog::getText(
        this,
        "New playlist",
        "Playlist name:",
        QLineEdit::Normal,
        QString(),
        &ok
    );
    if (!ok) {
        return;
    }

    const QString trimmedName = rawName.trimmed();
    if (trimmedName.isEmpty()) {
        return;
    }

    const std::vector<std::string> existing = controller.listPlaylists();
    const bool alreadyExists = std::any_of(
        existing.begin(),
        existing.end(),
        [&trimmedName](const std::string& pl) {
            return QString::fromStdString(pl).trimmed().compare(trimmedName, Qt::CaseInsensitive) == 0;
        }
    );

    if (alreadyExists) {
        QMessageBox::warning(
            this,
            "Duplicate playlist",
            QString("A playlist named \"%1\" already exists.").arg(trimmedName)
        );
        return;
    }

    if (controller.createPlaylist(trimmedName.toStdString())) {
        browseTabsDirty = true;
        rebuildBrowseTabs();
    }
}

void HomePage::onAddSongsToCurrentPlaylist() {
    if (currentPlaylistKey.isEmpty()) {
        return;
    }
    const QStringList selectedFiles = QFileDialog::getOpenFileNames(
        this,
        "Add songs to playlist",
        QString(),
        "Audio files (*.mp3 *.flac *.wav *.ogg *.m4a *.aac *.opus)"
    );
    if (selectedFiles.isEmpty()) {
        return;
    }

    std::vector<std::string> filePaths;
    filePaths.reserve(static_cast<std::size_t>(selectedFiles.size()));
    for (const QString& qf : selectedFiles) {
        filePaths.push_back(qf.toStdString());
    }

    loadLibraryFromFiles(filePaths, true);

    const std::string plName = currentPlaylistKey.toStdString();
    for (const std::string& fp : filePaths) {
        controller.addTrackToPlaylist(plName, std::filesystem::path(fp).generic_string());
    }

    browseTabsDirty = true;
    rebuildBrowseTabs();
    onPlaylistGroupSelected(currentPlaylistKey);
}

void HomePage::onImportFolderToCurrentPlaylist() {
    if (currentPlaylistKey.isEmpty()) {
        return;
    }
    const QString folder = QFileDialog::getExistingDirectory(
        this,
        "Import music folder into playlist",
        QString(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );
    if (folder.isEmpty()) {
        return;
    }

    const std::vector<std::string> files =
        LibraryLoader::getInstance().findAudioFilesInFolder(folder.toStdString());
    if (files.empty()) {
        return;
    }

    loadLibraryFromFiles(files, true);

    const std::string plName = currentPlaylistKey.toStdString();
    for (const std::string& fp : files) {
        controller.addTrackToPlaylist(plName, std::filesystem::path(fp).generic_string());
    }

    browseTabsDirty = true;
    rebuildBrowseTabs();
    onPlaylistGroupSelected(currentPlaylistKey);
}

void HomePage::onTopSongRequested(const std::string& filePath) {
    for (const Song& s : allLibrarySongs) {
        if (s.getFilePath().generic_string() == filePath) {
            lastReportedPosMs = 0;
            Player::getInstance().setPlaylist(allLibrarySongs);
            Player::getInstance().playSong(s);
            updateNowPlayingUI();
            return;
        }
    }
}

void HomePage::onStatsResetRequested() {
    controller.resetListeningStats();
    refreshStatsView();
}

void HomePage::onSearchTextChanged(const QString& text) {
    if (!tabWidget) {
        return;
    }
    const QString trimmed = text.trimmed();
    QWidget* curTab = tabWidget->currentWidget();
    if (curTab == homeTab) {
        rebuildFilteredSongs();
    } else if (curTab == playlistsUi.root) {
        if (!playlistInDetail) {
            rebuildGroupCards(GroupKind::Playlists, playlistsUi, playlistEntries, trimmed);
        }
    } else if (curTab == authorsUi.root) {
        if (!authorInDetail) {
            rebuildGroupCards(GroupKind::Authors, authorsUi, authorEntries, trimmed);
        }
    } else if (curTab == albumsUi.root) {
        if (!albumInDetail) {
            rebuildGroupCards(GroupKind::Albums, albumsUi, albumEntries, trimmed);
        }
    }
}

void HomePage::onTabChanged(int index) {
    if (!tabWidget) {
        return;
    }
    QWidget* curTab = tabWidget->widget(index);
    const bool isStats = (curTab == statsTab);

    if (!isStats && allLibrarySongs.empty() && controller.getSongCount() > 0) {
        allLibrarySongs = controller.getAllSongs();
        browseTabsDirty = true;
    }

    if (searchInput) {
        searchInput->setVisible(!isStats);
    }
    if (sortComboBox) {
        sortComboBox->setVisible(!isStats);
    }
    if (sortDirectionButton) {
        sortDirectionButton->setVisible(!isStats);
    }

    if (!isStats && searchInput) {
        const QString trimmed = searchInput->text().trimmed();
        if (curTab == homeTab) {
            searchInput->setPlaceholderText("Search songs...");
            rebuildFilteredSongs();
        } else if (curTab == playlistsUi.root) {
            searchInput->setPlaceholderText("Search playlists...");
            if (browseTabsDirty) {
                rebuildBrowseTabs();
            }
            if (!playlistInDetail) {
                rebuildGroupCards(GroupKind::Playlists, playlistsUi, playlistEntries, trimmed);
            } else {
                syncSelectionToPlayingTrack();
            }
        } else if (curTab == authorsUi.root) {
            searchInput->setPlaceholderText("Search authors...");
            if (browseTabsDirty) {
                rebuildBrowseTabs();
            }
            if (!authorInDetail) {
                rebuildGroupCards(GroupKind::Authors, authorsUi, authorEntries, trimmed);
            } else {
                syncSelectionToPlayingTrack();
            }
        } else if (curTab == albumsUi.root) {
            searchInput->setPlaceholderText("Search albums...");
            if (browseTabsDirty) {
                rebuildBrowseTabs();
            }
            if (!albumInDetail) {
                rebuildGroupCards(GroupKind::Albums, albumsUi, albumEntries, trimmed);
            } else {
                syncSelectionToPlayingTrack();
            }
        }
    }

    if (isStats) {
        refreshStatsView();
    }
}

void HomePage::onSortCriteriaChanged(int index) {
    if (index < 0 || !sortComboBox) {
        return;
    }
    const int dataVal = sortComboBox->itemData(index).toInt();
    currentSortField = static_cast<SortField>(dataVal);
    controller.setSortPreference(static_cast<int>(currentSortField), sortDescending);
    updateSortButtonText();
    rebuildFilteredSongs();
}

void HomePage::onSortDirectionClicked() {
    sortDescending = !sortDescending;
    controller.setSortPreference(static_cast<int>(currentSortField), sortDescending);
    updateSortButtonText();
    rebuildFilteredSongs();
}

void HomePage::onPlayPauseClicked() {
    if (Player::getInstance().isPlayingState()) {
        Player::getInstance().pause();
    } else {
        Player::getInstance().play();
    }
    updateNowPlayingUI();
}

void HomePage::onNextClicked() {
    lastReportedPosMs = 0;
    Player::getInstance().next();
    updateNowPlayingUI();
}

void HomePage::onPreviousClicked() {
    lastReportedPosMs = 0;
    Player::getInstance().previous();
    updateNowPlayingUI();
}

void HomePage::onShuffleClicked() {
    const bool nextShuffle = !Player::getInstance().isShuffle();
    Player::getInstance().setShuffle(nextShuffle);
    if (shuffleButton) {
        shuffleButton->setChecked(nextShuffle);
        shuffleButton->setText(nextShuffle ? "Shuffle: On" : "Shuffle: Off");
    }
}

void HomePage::onRepeatSongClicked() {
    repeatCurrentSong = !repeatCurrentSong;
    if (repeatSongButton) {
        repeatSongButton->setChecked(repeatCurrentSong);
        repeatSongButton->setText(repeatCurrentSong ? "Repeat Song: On" : "Repeat Song: Off");
    }
}

void HomePage::onRepeatListClicked() {
    repeatCurrentList = !repeatCurrentList;
    if (repeatListButton) {
        repeatListButton->setChecked(repeatCurrentList);
        repeatListButton->setText(repeatCurrentList ? "Repeat List: On" : "Repeat List: Off");
    }
}

void HomePage::onVolumeChanged(int value) {
    Player::getInstance().changeVolume(static_cast<float>(value) / 100.0f);
}

void HomePage::onPositionChanged(std::int64_t positionMs) {
    if (Player::getInstance().isPlayingState() && !isSeekingProgress) {
        if (lastReportedPosMs >= 0 && positionMs > lastReportedPosMs) {
            const std::int64_t delta = positionMs - lastReportedPosMs;
            const std::optional<Song> cur = Player::getInstance().getCurrentSong();
            if (cur.has_value()) {
                controller.addPlaybackDelta(*cur, delta);
            }
        }
    }
    lastReportedPosMs = positionMs;

    if (elapsedTimeLabel) {
        elapsedTimeLabel->setText(formatTimeMs(positionMs));
    }
    if (!isSeekingProgress && progressSlider) {
        progressSlider->setValue(static_cast<int>(std::clamp<std::int64_t>(positionMs, 0, progressSlider->maximum())));
    }
}

void HomePage::onDurationChanged(std::int64_t durationMs) {
    if (progressSlider) {
        progressSlider->setRange(0, static_cast<int>(std::max<std::int64_t>(0, durationMs)));
    }
    if (totalDurationLabel) {
        totalDurationLabel->setText(formatTimeMs(durationMs));
    }
}

void HomePage::onProgressSliderMoved(int value) {
    if (elapsedTimeLabel) {
        elapsedTimeLabel->setText(formatTimeMs(value));
    }
}

void HomePage::onProgressSliderPressed() {
    isSeekingProgress = true;
}

void HomePage::onProgressSliderReleased() {
    isSeekingProgress = false;
    if (progressSlider) {
        const std::int64_t seekPos = static_cast<std::int64_t>(progressSlider->value());
        lastReportedPosMs = seekPos;
        Player::getInstance().setPositionMs(seekPos);
    }
}