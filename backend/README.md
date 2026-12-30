# cutefish-music-backend

[Español](README.es.md)

The YouTube Music service for Music (cutefish-music). It is a windowless program that
the application starts the first time you search and that exits with it. It
receives requests on standard input and replies on standard output, one JSON
object per line:

    {"id": 1, "method": "search", "params": {"query": "soda stereo"}}
    {"id": 1, "result": {"tracks": [...]}}

| Method   | Parameters                             | Result        |
|----------|----------------------------------------|---------------|
| `search` | `query` and `kind`: none, `album`, `artist` or `playlist` | `tracks`, or `cards` with `kind` |
| `artist` | `id`, or `name` if unknown              | `id`, `name`, `subscribers`, `thumbs`, `tracks`, and the `albums`, `playlists` and `similar` cards |
| `artistSongs` | same as `artist`                   | `tracks`: most popular songs and songs from their albums |
| `collection` | `id` and `kind`: `album` or `playlist` | `title`, `subtitle`, `artists`, `thumbs` and `tracks` |
| `suggest` | `query`                                | `texts`: completions for what was typed |
| `lyrics` | same as `stream` and `album`; empty `id` if from disk | `synced`, `byWord`, `source` and `lines` (see `lyrics_store.dart`), or nothing if no lyrics |
| `stream` | `id`, `title`, `artists`, `duration`    | `url` for mpv   |
| `download` | same as `stream` plus `path`          | nothing: leaves the `.m4a` at `path`    |
| `cover`  | `url`, `path`                           | nothing: leaves the image at `path`    |

A card contains `kind`, `id`, `title`, `subtitle` and `thumbs`.

If something fails, an `error` with the reason is sent instead of `result`.

## Language

Error messages and the YouTube metadata language (`hl`) follow `CUTEFISH_MUSIC_LANG` (or `APOLO_LANG`)
(`en` by default, `es` for Spanish), set by the main application.

## Origin

`lib/dao` and `lib/dto` come from Apolo Music (commit 94c6a11), which in turn is
based on [ytm-rs](https://github.com/grapedjuice/aeri) (now aeri), by grapedjuice; both are GPL-3.0. `innertube_dao.dart` changes to receive the cache directory instead of asking Flutter for it, and `lyrics_dao.dart` drops translation and community lyrics. Original to this project are `catalog_dao.dart`, which gathers an artist's songs, `lyrics_store.dart`, which stores lyrics, `file_dao.dart`, which saves songs and covers, and `adts.dart`, which builds the `.m4a` from the AAC chunks delivered by YouTube.

It does not use an official API: it may stop working if YouTube changes something.
