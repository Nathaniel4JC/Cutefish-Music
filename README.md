<p align="center">
  <img src="iconos-svg/app/cutefish-music.svg" alt="Cutefish Music" width="96">
</p>

<h1 align="center">Cutefish Music</h1>

<p align="center">A native music player for the Cutefish desktop, with your local library and YouTube Music in one place.</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-blue.svg" alt="License: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/version-1.0.7-blue.svg" alt="Version 1.0.7">
  <a href="README.es.md"><img src="https://img.shields.io/badge/idioma-espa%C3%B1ol-blue.svg" alt="Español"></a>
</p>

![Cutefish Music](docs/screenshots/en/songs.png)

## What is it

**Cutefish Music** (codename `cutefish-music`, launcher name **Music**) is a desktop music player made for Cutefish. It is written in C++ with the Cutefish Toolkit and backed by a Dart service for YouTube Music.

It brings the files on your computer and YouTube Music together in one library: browse your albums and artists, search YouTube, sign in to your YouTube Music account, follow synced lyrics, shape the sound with a nine-band equalizer, and keep your favourite songs one click away.

## Features

- **Local music library** — add folders or individual files (or drag them onto the window) and browse by Songs, Albums, Artists, Genres or Recently Added. Cover art comes from tags or album folders, and your audio files are never modified.
- **Settings panel** — open **Music → Settings…** from the menu bar (or press **Ctrl+,**) for a frosted panel styled like the equalizer. It holds:
  - **Mono Audio**, **Gapless Playback** and **Normalize Volume** switches, applied live to the audio engine.
  - **Crossfade**: an on/off switch and a 1–5 second slider. The same options remain in **Controls → Crossfade**.
  - **Menubar player**: turns the top-bar mini player off or on.
  - **YouTube Music**: turns the integration off or on, and signs in to your account through the browser to show your YouTube Music library under **Your Library** in the sidebar.
  - **Updates**: checks GitHub for a newer release and shows it, with a drop-down to either ask before downloading and installing or do it automatically.
- **YouTube Music integration** — search for songs, albums, artists and playlists, pick from suggestions, open an artist's channel, or play only one artist's tracks. Save songs to your library and download them for offline listening. After signing in, all requests use your account and **Your Library** lists your own playlists, albums and liked music.
- **Synced lyrics** — follow the song word by word over a blurred cover backdrop, with a word-by-word highlight when timings allow. Click any line to jump to that point. On the lyrics page the floating playback panel glides to the centre of the window, then returns to the content when you close the lyrics with the header button or `Escape`.
- **Nine-band equalizer** — nine bands from **62 Hz to 16 kHz**, each from **−12 to +12 dB**, with built-in presets and your own **saved custom presets**. Open it from **Controls → Equalizer** or with **Ctrl+Shift+E**; settings are remembered across restarts.
- **Likes and Favourites** — heart songs from the playback panel, the lyrics page, the album/playlist header, or beside each song's name in lists. Likes are stored in the library and gathered in a **Favourites** page in the sidebar (Ctrl+9).
- **Cutefish-native interface** — a full-height translucent sidebar with a search bar styled like Cutefish Settings, a floating rounded playback panel with frosted glass blur that expands smoothly on hover, header buttons based on the toolkit's `HeaderButton` and `NavigationButtons`, light and dark themes, and the toolkit's native dialogs, menus and drop-downs. It also follows the desktop's **Reduce Transparency** setting: with it on, the sidebar, top bar, player panel and dialogs use solid theme colours instead of blur and glass.
- **Floating playback panel** — by default it shows only the cover, song details and timeline; hover to expand previous/play/next, the like button, shuffle/repeat/mute and volume. Its frosted backdrop uses the same blur and tint as context menus, and it centres smoothly on the lyrics page.
- **System language** — the interface follows the language of the Cutefish session (Spanish or English; other languages use English). `CUTEFISH_MUSIC_LANG=es` or `CUTEFISH_MUSIC_LANG=en` overrides it.
- **Playback essentials** — queue, shuffle, repeat, media keys, MPRIS, top-bar and dock menus, per-song notifications (can be turned off), drag and drop, opening music files from Files, single-instance behaviour, and continuing playback without the window.
- **Top-bar mini player** — the song title in the top bar opens a compact glass panel with the album art on the left and the song details, timeline and previous/play/next controls on the right. Left-click opens the mini player; right-click opens its context menu (play/pause, previous/next, open Music and quit).
- **Playlists** — mix local and YouTube songs in your own playlists; add several songs at once with Ctrl or Shift, and download the YouTube songs of a playlist.
- **Updates** — checked from the GitHub releases page; a new version can be installed from Settings (the `.deb` is downloaded and installed with your permission).

## Screenshots

| Songs and expanded player | Compact player (hover to expand) |
| --- | --- |
| ![Songs](docs/screenshots/en/songs.png) | ![Compact player](docs/screenshots/en/player-collapsed.png) |

| Settings | Equalizer |
| --- | --- |
| ![Settings](docs/screenshots/en/settings.png) | ![Equalizer](docs/screenshots/en/equalizer.png) |

| Likes in song rows | Favourites page |
| --- | --- |
| ![Likes](docs/screenshots/en/likes.png) | ![Favourites](docs/screenshots/en/favourites.png) |

| Lyrics | YouTube Music search |
| --- | --- |
| ![Lyrics](docs/screenshots/en/lyrics.png) | ![YouTube](docs/screenshots/en/youtube.png) |

| Albums | About |
| --- | --- |
| ![Albums](docs/screenshots/en/albums.png) | ![About](docs/screenshots/en/about.png) |

## Install

For Debian 13 with Cutefish on 64-bit (amd64) computers. Download the `.deb` from the [latest release](https://github.com/Nathaniel4JC/Cutefish-Music/releases/latest) and install it from the folder where it was saved:

```sh
sudo apt install ./cutefish-music-1.0.7.deb
```

`apt` installs any missing dependencies. The app appears in the launcher as **Music** with the Cutefish Music icon. To uninstall it:

```sh
sudo apt remove cutefish-music
```

Your library, playlists, downloads and settings are kept. If you used the older package name, this package replaces it cleanly.

## Build from source

**1. Dependencies.** `cutefish-toolkit` comes from the Cutefish repository; if you use that desktop, it is already configured.

```sh
sudo apt install git curl unzip build-essential cmake ninja-build pkg-config \
    cutefish-toolkit libmpv-dev libtag-dev libsqlite3-dev libssl-dev libsecret-1-dev
```

TagLib must be 2.0 or later.

**2. The Dart SDK**, for the YouTube service. It is only needed at build time. If `dart` is already in your `PATH`, skip this step.

```sh
mkdir -p ~/.local/opt
curl -Lo /tmp/dart.zip https://storage.googleapis.com/dart-archive/channels/stable/release/latest/sdk/dartsdk-linux-x64-release.zip
unzip -q /tmp/dart.zip -d ~/.local/opt
```

The build looks for `dart` in `PATH` and in `~/.local/opt/dart-sdk/bin`. It also builds without Dart, with local music only.

**3. Build and install** in your user account, without sudo:

```sh
git clone https://github.com/Nathaniel4JC/Cutefish-Music.git
cd Cutefish-Music
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

It appears in the launcher as **Music**. To update, run `git pull` and repeat the last two commands.

## Usage

| To… | Do this |
| --- | --- |
| Open Settings | **Music → Settings…** in the menu bar, or Ctrl+, |
| Change the language | It follows the Cutefish session language; override with `CUTEFISH_MUSIC_LANG=es` or `en` |
| Add music | The + button at the top, Ctrl+O, or drag folders into the window |
| Expand or collapse the player | Hover over the floating panel at the bottom; at rest it shows the cover, song details and timeline |
| Like or unlike a song | The heart in the playback panel (between Next and the cover), the lyrics page, an album/playlist header (after Shuffle), or beside the song name in a row (visible on hover) |
| See liked songs | **Favourites** in the sidebar, below Recently Added, or Ctrl+9 |
| Adjust the equalizer | **Controls → Equalizer** or Ctrl+Shift+E: nine bands from 62 Hz to 16 kHz, presets, −12 to +12 dB |
| Save your own equalizer preset | Move the bands, press **Save…** in the equalizer, type a name and press Enter; it stays in the preset drop-down |
| Change crossfade | **Settings → Crossfade**, or **Controls → Crossfade** |
| View lyrics | Click the cover in the player, or Ctrl+L |
| Jump to part of a song | Click that line in the lyrics |
| Close the lyrics | The chevron button at the top right, or Escape |
| Search YouTube | **Search** in the sidebar, or Ctrl+6; choose a suggestion or press Enter |
| Search albums, artists or playlists | The filters below the YouTube search box |
| Sign in to YouTube Music | **Settings → YouTube Music → Sign In…**; sign in in the browser that opens, and your library appears in the sidebar |
| Listen to only one artist | Double-click a song in search results: when it ends, only that artist's tracks follow. On any other song, right-click → **Play Only This Artist** |
| Open an artist's channel | Click their name in the playback panel or album header, or right-click a song → **Go to artist** |
| Control it from the top bar | Click the song title next to the clock for the mini player; right-click for a short menu. It can be hidden from Settings |
| Search the library or YouTube | The search bar at the top of the sidebar, or Ctrl+F |
| Keep listening without the window | Close the window while music is playing; bring it back from the top bar. To quit: Ctrl+Q, or **Quit** in the top-bar right-click menu |
| Open a music file | Double-click it in Files: it is added to the library and starts playing |
| Turn off per-song notifications | **Controls → Notify on Song Change** |
| Save a YouTube song | The + button on its row |
| Download it for offline listening | The cloud button on its row |
| Create a playlist or add to one | Right-click songs → **Add to Playlist** |
| Download the YouTube songs of a playlist | Right-click the playlist → **Download** |
| Select multiple songs | Ctrl or Shift while clicking |
| Pause or skip tracks | Space, Ctrl+→ and Ctrl+← |

The icon on each YouTube song shows its state: **+** not saved, **cloud** saved but needs internet, **arrow** downloading, **check mark** available offline.

### Where things are stored

| What | Where |
| --- | --- |
| Library, likes and playlists | `~/.local/share/cutefish-music/biblioteca.db` |
| YouTube downloads (.m4a) | `~/.local/share/cutefish-music/descargas` |
| Covers and lyrics | `~/.cache/cutefish-music` |
| Settings, equalizer presets and window state | `~/.config/cutefish/cutefish-music.conf` |
| YouTube Music session | `~/.local/share/cutefish-music/youtube-cookies.txt` (only when signed in) |

## About YouTube

Cutefish Music is not affiliated with YouTube or Google and does not use an official API, so searching or playback may fail when YouTube changes something. Respect artists' rights and YouTube's terms, which limit downloads. Signing in copies the session cookies from your browser (Firefox, Chromium, Chrome, Brave, Edge, Vivaldi, Ardia or other Chromium-based browsers) after you sign in at music.youtube.com; signing out deletes the stored copy.

## About lyrics

Lyrics come from [Unison](https://unison.betterlyrics.org), [LRCLIB](https://lrclib.net) and YouTube Music. When you open the lyrics, the title, artist, album and duration of the song are sent to them — including songs from your disk; the file itself and its path are never sent. Many providers only indicate when each line starts: in those cases word-by-word progress is estimated.

## Not currently planned

**Spotify integration is not currently planned.** Spotify's official API does not allow full-track playback for free accounts or native streaming in third-party apps, and Premium full playback would require an unofficial client or controlling the separate Spotify app. It is therefore out of scope for now.

## Development

The project is laid out so each part can be read and changed on its own:

- `src/core`: library and likes/playlists in SQLite, queue, downloads, equalizer model, audio engine via mpv, preferences (`preferences.*`), update checker (`updater.*`), YouTube account and browser session import (`youtubeauth.*`, `browsercookies.*`); knows nothing about the interface.
- `src/views`: the Cutefish Toolkit window, pages, floating playback panel (`playerbar.*`), equalizer (`equalizerdialog.*`), settings panel (`settingsdialog.*`) and likes button.
- `src/i18n.h`, `src/i18n.cpp`, `backend/lib/i18n.dart`: English/Spanish translations; the language follows the system or `CUTEFISH_MUSIC_LANG`.
- `backend`: the YouTube service, in Dart, running in a separate process; its protocol is in [backend/README.md](backend/README.md).
- `src/version.cpp`: name, version and credits.
- `cutefish-music --version`: prints the name and version and exits without opening the window.
- `packaging/compilar-deb.sh`: builds, tests and packages the `.deb`.
- `docs/screenshots`: UI captures in English and Spanish, generated from the test suite.

The tests need no screen, sound card or internet, and save a screenshot of each screen in `build/capturas`:

```sh
ctest --test-dir build -j6 --output-on-failure
```

Run the suite in Spanish with `CUTEFISH_MUSIC_LANG=es ctest ...`. This other test actually searches, plays and downloads from YouTube:

```sh
./build/cutefish-music-coretest internet build/cutefish-music-backend
```

### Create the installer

```sh
packaging/compilar-deb.sh
```

Builds, runs the tests and leaves `build/cutefish-music-<version>.deb`. The version comes from `src/version.cpp`. Use `--sin-pruebas` to skip the tests.

## Credits

- **Nathaniel4JC**: Cutefish Music — application, interface, settings, updates, account sign-in, nine-band equalizer, floating playback panel, likes and Favourites, READMEs and packaging.
- **Ing. Ricardo Escobedo**, Software Escobedo: original Apolo Cutefish development and design, on which this application is built. Copyright 2026 Ing. Ricardo Escobedo, Software Escobedo.
- **[ytm-rs](https://github.com/grapedjuice/aeri)** (now aeri), by [grapedjuice](https://github.com/grapedjuice) and contributors: the YouTube service is a Dart adaptation of their work.
- **Unison** and **LRCLIB**: lyrics.
- Built with Cutefish Toolkit, [mpv](https://mpv.io), [TagLib](https://taglib.org), [SQLite](https://sqlite.org), OpenSSL and libsecret.

## License

[GPL-3.0](LICENSE), the same as ytm-rs and Apolo Music.
