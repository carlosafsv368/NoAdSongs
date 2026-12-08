#pragma once

#include "Song.hpp"

#include <QByteArray>
#include <QPixmap>
#include <QPoint>
#include <QString>
#include <QWidget>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

class Controller;
class QCloseEvent;
class QComboBox;
class QFrame;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QProgressBar;
class QPushButton;
class QResizeEvent;
class QScrollArea;
class QSlider;
class QTabWidget;
class QVBoxLayout;
class SongItemDelegate;
class StatsTab;

class HomePage : public QWidget {
    Q_OBJECT

public:
    enum class Theme {
        Dark,
        Light
    };

    enum class SortField {
        Title = 0,
        Author = 1,
        Album = 2,
        Duration = 3
    };

    enum class GroupKind {
        Playlists,
        Authors,
        Albums
    };

    struct GroupEntryData {
        QString displayText;
        QString filterKey;
        QPixmap cover;
        std::int64_t totalDurationMs = 0;
        int trackCount = 0;
    };

    struct GroupSortState {
        SortField field = SortField::Title;
        bool descending = false;
    };

    explicit HomePage(Controller& controller, QWidget* parent = nullptr);
    ~HomePage() override;

    void applyTheme(Theme theme);
    void refreshSongs(const std::vector<Song>& songs);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private slots:
    void startInitialLibraryLoad();
    void onLoadFolderClicked();
    void onThemeToggleClicked();
    void onSongItemClicked(QListWidgetItem* item);
    void onMoreOptionsClicked(int visibleRow, const QPoint& globalPos);
    void onSearchTextChanged(const QString& text);
    void onTabChanged(int index);
    void onSortCriteriaChanged(int index);
    void onSortDirectionClicked();

    void onPlayPauseClicked();
    void onNextClicked();
    void onPreviousClicked();
    void onShuffleClicked();
    void onRepeatSongClicked();
    void onRepeatListClicked();
    void onVolumeChanged(int value);

    void onPositionChanged(std::int64_t positionMs);
    void onDurationChanged(std::int64_t durationMs);
    void onProgressSliderMoved(int value);
    void onProgressSliderPressed();
    void onProgressSliderReleased();

    void onPlaylistMoreRequested(const QString& playlistName, const QPoint& globalPos);
    void onPlaylistGroupSelected(const QString& playlistName);
    void onAuthorGroupSelected(const QString& authorName);
    void onAlbumGroupSelected(const QString& albumName);
    void onCreatePlaylistRequested();
    void onAddSongsToCurrentPlaylist();
    void onImportFolderToCurrentPlaylist();
    void onTopSongRequested(const std::string& filePath);
    void onStatsResetRequested();

private:
    struct GroupedTabUi {
        QWidget* root = nullptr;
        QLabel* titleLabel = nullptr;
        QLabel* durationLabel = nullptr;
        QPushButton* backButton = nullptr;
        QLineEdit* localSearchInput = nullptr;
        QComboBox* localSortComboBox = nullptr;
        QPushButton* localSortDirButton = nullptr;
        QPushButton* addSongsButton = nullptr;
        QPushButton* importFolderButton = nullptr;
        QPushButton* createPlaylistButton = nullptr;

        QScrollArea* groupsScrollArea = nullptr;
        QWidget* groupsContainer = nullptr;
        QVBoxLayout* groupsLayout = nullptr;

        QListWidget* songsList = nullptr;
        SongItemDelegate* songsDelegate = nullptr;
    };

    void restoreSortPreference();
    void restoreThemePreference();
    void restoreWindowSizePreference();
    void saveWindowSizePreference();
    void updateThemeButtonText();
    void connectPlayerSignals();
    void setupContainers();
    void setupHeader();
    void setupFilterBar();
    void setupProgressBar();
    void setupTabs();
    void setupControlBar();
    void applyTooltips();
    void applyStyles();

    void buildGroupedTabUi(GroupKind kind, const QString& headerTitle, GroupedTabUi& ui);
    void wireGroupSongList(GroupKind kind, GroupedTabUi& ui, std::vector<Song>& songsBuffer);

    static QString groupPrefixKey(GroupKind kind, const QString& key);
    GroupSortState getGroupSortState(GroupKind kind, const QString& key) const;
    void setGroupSortState(GroupKind kind, const QString& key, SortField field, bool descending);
    void syncGroupDetailControls(GroupKind kind, const QString& key);
    void syncSelectionToPlayingTrack();

    void refreshStatsView();
    void updateSortButtonText();
    void syncListSelectionToCurrentTrack();
    static QString formatTimeMs(std::int64_t ms);
    void updateNowPlayingUI();

    QPixmap loadPlaylistCover(const std::string& name,
                              const std::vector<std::string>& tracks,
                              const std::unordered_map<std::string, const Song*>& songByPath) const;

    void rebuildGroupCards(GroupKind kind,
                           GroupedTabUi& ui,
                           const std::vector<GroupEntryData>& entries,
                           const QString& filter);
    void rebuildGroupSongsForKind(GroupKind kind);
    void openGroupDetail(GroupKind kind,
                         const QString& key,
                         const QString& titleText,
                         const std::vector<Song>& matching,
                         std::int64_t totalMs);
    void clearGroupView(GroupKind kind);
    void rebuildBrowseTabs();

    int mapVisibleRowToControllerIndex(int visibleRow) const;
    void showLyricsDialog(const Song& song);
    void showEditSongDialogForSong(const Song& targetSong);
    void openSongContextMenu(const Song& targetSong, const QPoint& globalPos);

    void rebuildFilteredSongs();
    void loadLibraryFromFiles(const std::vector<std::string>& files, bool mergeIntoExisting);
    void renamePlaylist(const std::string& oldName, const std::string& newName);
    void deletePlaylistOnly(const std::string& name);

    Controller& controller;
    Theme currentTheme = Theme::Dark;
    SortField currentSortField = SortField::Title;
    bool sortDescending = false;
    bool repeatCurrentSong = false;
    bool repeatCurrentList = false;
    bool isSeekingProgress = false;
    bool restoringWindowGeometry = false;
    std::int64_t lastReportedPosMs = 0;

    QVBoxLayout* mainLayout = nullptr;
    QHBoxLayout* headerLayout = nullptr;
    QHBoxLayout* filterBarLayout = nullptr;

    QLabel* titleLabel = nullptr;
    QPushButton* themeToggleButton = nullptr;
    QPushButton* loadFolderButton = nullptr;
    QLineEdit* searchInput = nullptr;
    QComboBox* sortComboBox = nullptr;
    QPushButton* sortDirectionButton = nullptr;
    QProgressBar* loadingProgressBar = nullptr;

    QTabWidget* tabWidget = nullptr;
    QWidget* homeTab = nullptr;
    QListWidget* songList = nullptr;
    SongItemDelegate* songDelegate = nullptr;

    GroupedTabUi playlistsUi;
    GroupedTabUi authorsUi;
    GroupedTabUi albumsUi;

    StatsTab* statsTab = nullptr;

    QFrame* controlBar = nullptr;
    QLabel* currentTrackLabel = nullptr;
    QPushButton* prevButton = nullptr;
    QPushButton* playPauseButton = nullptr;
    QPushButton* nextButton = nullptr;
    QPushButton* shuffleButton = nullptr;
    QPushButton* repeatSongButton = nullptr;
    QPushButton* repeatListButton = nullptr;
    QLabel* volumeLabel = nullptr;
    QSlider* volumeSlider = nullptr;
    QLabel* elapsedTimeLabel = nullptr;
    QSlider* progressSlider = nullptr;
    QLabel* totalDurationLabel = nullptr;

    std::vector<Song> allLibrarySongs;
    std::vector<int> visibleIndices;
    std::vector<Song> visibleSongs;

    std::vector<GroupEntryData> playlistEntries;
    std::vector<GroupEntryData> authorEntries;
    std::vector<GroupEntryData> albumEntries;

    bool playlistInDetail = false;
    QString currentPlaylistKey;
    std::vector<Song> rawPlaylistGroupSongs;
    std::vector<Song> playlistGroupSongs;

    bool authorInDetail = false;
    QString currentAuthorKey;
    std::vector<Song> rawAuthorGroupSongs;
    std::vector<Song> authorGroupSongs;

    bool albumInDetail = false;
    QString currentAlbumKey;
    std::vector<Song> rawAlbumGroupSongs;
    std::vector<Song> albumGroupSongs;

    std::unordered_map<std::string, std::string> playlistCoverByName;
    std::unordered_map<std::string, GroupSortState> groupSortByCompositeKey;
    std::unordered_map<std::string, QString> groupSearchByCompositeKey;
};