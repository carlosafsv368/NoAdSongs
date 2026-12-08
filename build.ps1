$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH

$MOC     = "C:\msys64\ucrt64\share\qt6\bin\moc.exe"
$GXX     = "C:\msys64\ucrt64\bin\g++.exe"
$WINDRES = "C:\msys64\ucrt64\bin\windres.exe"
$PKG     = "C:\msys64\ucrt64\bin\pkg-config.exe"

& $MOC view\HomePage.hpp -o moc_HomePage.cpp
& $MOC view\SongItemDelegate.hpp -o moc_SongItemDelegate.cpp
& $MOC view\StatsTab.hpp -o moc_StatsTab.cpp

$icoFull = (Resolve-Path ".\icon\icon.ico").Path -replace '\\', '/'
Set-Content -Path ".\app.rc" -Value ("IDI_ICON1 ICON `"$icoFull`"") -Encoding Ascii
& $WINDRES --preprocessor="C:\msys64\ucrt64\bin\gcc.exe -E -xc -DRC_INVOKED" app.rc -O coff -o app_res.o
if ($LASTEXITCODE -ne 0) {
    Write-Error "Falha ao compilar app.rc com windres."
    exit $LASTEXITCODE
}

$pkgs = @("Qt6Widgets", "Qt6Gui", "Qt6Core", "Qt6Multimedia", "libavformat", "libavcodec", "libavutil", "libswscale")
$cflags = (& $PKG --cflags @pkgs) -split '\s+' | Where-Object { $_ }
$libs   = (& $PKG --libs @pkgs) -split '\s+' | Where-Object { $_ }

& $GXX -std=c++20 -O2 -Wall -Wextra -fPIC `
  -I. -Iview -Icontroller -Imodel `
  @cflags `
  view\main.cpp `
  view\HomePage.cpp `
  view\SongItemDelegate.cpp `
  view\StatsTab.cpp `
  controller\Controller.cpp `
  controller\LibraryLoader.cpp `
  controller\Player.cpp `
  model\CoverExtractor.cpp `
  model\LibraryStateStore.cpp `
  model\ListeningStats.cpp `
  model\PlaylistManager.cpp `
  model\MetadataCache.cpp `
  model\MetadataExtractor.cpp `
  model\Song.cpp `
  moc_HomePage.cpp `
  moc_SongItemDelegate.cpp `
  moc_StatsTab.cpp `
  app_res.o `
  -mwindows `
  @libs `
  -o NoAdSongs.exe

if ($LASTEXITCODE -eq 0) {
    New-Item -ItemType Directory -Path ".\NoAdSongs_dist" -Force | Out-Null
    Copy-Item ".\NoAdSongs.exe" -Destination ".\NoAdSongs_dist\NoAdSongs.exe" -Force
    if (Test-Path ".\icon") {
        Copy-Item ".\icon" -Destination ".\NoAdSongs_dist\icon" -Recurse -Force
    }
    Start-Process ".\NoAdSongs.exe"
}
