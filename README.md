[![español](https://img.shields.io/badge/idioma-espa%C3%B1ol-blue)](README.es.md)

# Music

Your music and YouTube's, in one player for Cutefish.

Codename: `cutefish-music`. Based on [Apolo Cutefish](https://github.com/RicardoSync/apolo-cutefish).

[![Song list](docs/canciones.png)](docs/canciones.png)

## What is it

A music player for the Cutefish desktop, in the style of classic iTunes. It brings together the files on your computer and YouTube songs in the same library, so you can listen with an internet connection or download them for offline use.

- **Your music**: reads your folders and organizes them by songs, albums, artists and genres, with cover art. Your files are never modified.
- **YouTube**: search for songs, albums, artists and playlists; play, save and download them without an account.
- **Artists**: open their channel and listen only to their tracks.
- **Lyrics**: follow along word by word over a blurred cover.
- **Playlists**: mix songs from your disk and from YouTube.
- **Equalizer**: nine bands from 62 Hz to 16 kHz (−12 to +12 dB), with presets (Flat, Bass, Classical, Dance, Rock, Treble…) and your own saved presets, in a frosted-glass popup window from the "Controls" menu or with Ctrl+Shift+E.
- **Floating controls**: the full-height sidebar runs to the bottom, and playback controls float over the content in a more rounded frosted panel that shows just the song and timeline until the pointer hovers over it, then expands with the transport and volume controls.
- **Likes**: heart songs from the playback panel, the lyrics page, the album header or in a fixed column beside each song's name in lists (revealed on hover); saved in the library and collected in the **Favourites** page below Recently Added.
- **Frosted top bar**: content scrolling beneath the header blurs and fades in behind it with the Cutefish toolkit `HeaderBackdrop`.
- **The essentials**: shuffle, repeat, queue, media keys, drag and drop, light and dark themes.

This edition starts at version **0.0.1** and bumps the last number with every change.

## Who it's for

For anyone using Cutefish who wants an application made for their desktop, not a web page inside a window. Also for those who keep their music in folders and fill in the gaps with YouTube.

## Why

[Apolo Music](https://github.com/RicardoSync/Apolo-Music) already existed for the phone. Music (codename `cutefish-music`) brings the same idea to the desktop: written in C++ with the Cutefish toolkit, backed by the same YouTube service in Dart.

## Language

This build includes both **English** (default) and **Spanish** translations.

- English is used by default; the YouTube service also requests English metadata.
- To use the original Spanish interface, launch the app with:

  ```sh
  CUTEFISH_MUSIC_LANG=es cutefish-music
  ```

  (or `CUTEFISH_MUSIC_LANG=es cutefish-music` if you built it from source; `APOLO_LANG=es` is also accepted).

## Install

For Debian 13 with Cutefish, on 64-bit (amd64) computers. Download the `.deb` from the [latest release](https://github.com/RicardoSync/apolo-cutefish/releases/latest) and install it from the folder where it was saved:

```
sudo apt install ./cutefish-music-0.0.9.deb
```

`apt` installs any missing dependencies. It appears in the launcher as **Music**. To uninstall: `sudo apt remove cutefish-music`; your library and downloads are kept.

If you previously compiled it in your user account, remove that copy so the launcher opens the packaged version:

```
rm -r ~/.local/bin/reproductor ~/.local/libexec/apolo-cutefish \
    ~/.local/share/reproductor/logos \
    ~/.local/share/applications/apolo-cutefish.desktop \
    ~/.local/share/icons/hicolor/scalable/apps/apolo-cutefish.svg
```

## Build from source

**1. Dependencies.** `cutefish-toolkit` comes from the Cutefish repository; if you use that desktop, it is already configured.

```
sudo apt install git curl unzip build-essential cmake ninja-build pkg-config \
    cutefish-toolkit libmpv-dev libtag-dev libsqlite3-dev
```

TagLib must be 2.0 or later.

**2. The Dart SDK**, for the YouTube part. Only needed at build time. If you already have `dart` in your PATH, skip this step.

```
mkdir -p ~/.local/opt
curl -Lo /tmp/dart.zip https://storage.googleapis.com/dart-archive/channels/stable/release/latest/sdk/dartsdk-linux-x64-release.zip
unzip -q /tmp/dart.zip -d ~/.local/opt
```

It also builds without Dart, with local music only.

**3. Build and install** in your user account, without sudo:

```
git clone https://github.com/RicardoSync/apolo-cutefish.git
cd apolo-cutefish
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

It appears in the launcher as **Music**. Existing libraries and settings under the old `reproductor` name are moved automatically on first launch. To update, run `git pull` and repeat the last two commands.

## Usage

| To… | Do this |
| --- | --- |
| Add music | The + button at the top, Ctrl+O, or drag folders into the window |
| Search YouTube | "Search" in the sidebar, or Ctrl+6; choose a suggestion or press Enter |
| Search albums, artists or playlists | The filters below the YouTube search box |
| Listen to only one artist | Double-click a song in search results: when it ends, only their tracks follow. On any other song, right-click, "Play Only This Artist" |
| Open an artist's channel | Click their name in the bottom panel, or right-click a song, "Go to artist" |
| Control it from the top bar | Click the song title next to the clock; right-click for a short menu. Also available in the dock menu |
| Keep listening without the window | Close it while music is playing; bring it back from the top bar. To quit: Ctrl+Q, or "Quit" from the top-bar right-click menu |
| Open a music file | Double-click in Files: it is added to the library and starts playing |
| Turn off per-song notifications | "Controls" menu, "Notify on Song Change" |
| Adjust the equalizer | "Controls" menu, "Equalizer" or Ctrl+Shift+E: nine bands from 62 Hz to 16 kHz, presets, −12 to +12 dB |
| View lyrics | Click the cover in the bottom panel, or Ctrl+L |
| Jump to a part of the song | Click that line of the lyrics |
| Save a YouTube song | The + button on its row |
| Download it for offline listening | The cloud button on its row |
| Create a playlist or add to one | Right-click songs, "Add to Playlist" |
| Download the YouTube songs of a playlist | Right-click the playlist, "Download" |
| Select multiple songs | Ctrl or Shift while clicking |
| Pause or skip tracks | Space, Ctrl+→ and Ctrl+← |

The icon on each YouTube song shows its state: **+** not saved, **cloud** saved but needs internet, **arrow** downloading, **check mark** available offline.

[![Albums](docs/albumes.png)](docs/albumes.png)

### Where things are stored

| What | Where |
| --- | --- |
| Library and playlists | `~/.local/share/cutefish-music/biblioteca.db` |
| YouTube downloads (.m4a) | `~/.local/share/cutefish-music/descargas` |
| Covers and lyrics | `~/.cache/cutefish-music` |

## About YouTube

Music is not affiliated with YouTube or Google and does not use an official API, so searching or playback may fail when YouTube changes something. Respect artists' rights and YouTube's terms, which limit downloads.

## About lyrics

Lyrics come from [Unison](https://unison.betterlyrics.org), [LRCLIB](https://lrclib.net) and YouTube Music. When you open the lyrics, the title, artist, album and duration of the song are sent to them — including songs from your disk; the file itself and its path are never sent. Many providers only indicate when each line starts: in those cases word-by-word progress is estimated.

## Not currently planned

**Spotify integration is not currently planned.** Spotify's official API does not allow full-track playback for free accounts or native streaming in third-party apps, and Premium full playback would require an unofficial client or controlling the separate Spotify app. It is therefore out of scope for now.

## Development

- `src/core`: library, queue, downloads and audio engine; knows nothing about the interface.
- `src/i18n.h`, `src/i18n.cpp`, `backend/lib/i18n.dart`: English/Spanish translations (`CUTEFISH_MUSIC_LANG`).
- `src/views`: the window and its pages.
- `backend`: the YouTube service, in Dart, running in a separate process; its protocol is in [backend/README.md](backend/README.md).
- `src/version.cpp`: name, version and credits (version 0.0.x, bumped on every change).
- `src/core/equalizer.*` and `src/views/equalizerdialog.*`: nine-band equalizer (mpv `lavfi` filters), presets and its popup.
- `src/views/playerbar.*`: floating rounded playback panel over the content area.

The tests need no screen, sound card or internet, and save a screenshot of each screen in `build/capturas`:

```
ctest --test-dir build -j6 --output-on-failure
```

This other test actually searches, plays and downloads from YouTube:

```
./build/cutefish-music-coretest internet build/cutefish-music-backend
```

### Create the installer

```
packaging/compilar-deb.sh
```

Builds, runs the tests and leaves `build/cutefish-music-<version>.deb`. The version comes from `src/version.cpp`. Use `--sin-pruebas` to skip the tests.

Still to do: a start page with recommendations and radio.

## Credits

- **[ytm-rs](https://github.com/grapedjuice/aeri)**, now called aeri, by [grapedjuice](https://github.com/grapedjuice) and contributors: the YouTube service is a Dart adaptation of their work. Without that project, this part would not exist.
- **Ing. Ricardo Escobedo**, Software Escobedo: original Apolo Cutefish development and design.
- **Nathaniel4JC**: this edition (English translation, Music rebrand, nine-band equalizer with presets, floating controls panel, About page).
- **Unison** and **LRCLIB**: lyrics.
- Built with Cutefish Toolkit, [mpv](https://mpv.io), [TagLib](https://taglib.org) and [SQLite](https://sqlite.org).
- English translation, rebrand to Music, equalizer and About page: AI-assisted contribution based on the original Spanish strings.

## License

[GPL-3.0](LICENSE), the same as ytm-rs and Apolo Music.
