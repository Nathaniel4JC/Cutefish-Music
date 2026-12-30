# cutefish-music-backend

El servicio de YouTube Music de Music (cutefish-music). Es un programa sin ventana que
la aplicación abre al buscar por primera vez y que termina con ella. Recibe
pedidos por la entrada estándar y contesta por la salida, un objeto JSON por
línea:

    {"id": 1, "method": "search", "params": {"query": "soda stereo"}}
    {"id": 1, "result": {"tracks": [...]}}

| Método   | Parámetros                             | Resultado        |
|----------|----------------------------------------|------------------|
| `search` | `query` y `kind`: nada, `album`, `artist` o `playlist` | `tracks`, o `cards` con `kind` |
| `artist` | `id`, o `name` si no se conoce         | `id`, `name`, `subscribers`, `thumbs`, `tracks`, y las tarjetas `albums`, `playlists` y `similar` |
| `artistSongs` | los de `artist`                   | `tracks`: las más escuchadas y las de sus discos |
| `collection` | `id` y `kind`: `album` o `playlist` | `title`, `subtitle`, `artists`, `thumbs` y `tracks` |
| `suggest` | `query`                               | `texts`: formas de terminar lo escrito |
| `lyrics` | los de `stream` y `album`; `id` vacío si es del disco | `synced`, `byWord`, `source` y `lines` (ver `lyrics_store.dart`), o nada si no hay letra |
| `stream` | `id`, `title`, `artists`, `duration`   | `url` para mpv   |
| `download` | los de `stream` y `path`             | nada: deja el `.m4a` en `path`    |
| `cover`  | `url`, `path`                          | nada: deja la imagen en `path`    |

Una tarjeta lleva `kind`, `id`, `title`, `subtitle` y `thumbs`.

Si algo falla, en lugar de `result` llega `error` con el motivo.

## Origen

`lib/dao` y `lib/dto` vienen de Apolo Music (commit 94c6a11), que a su vez se
basa en [ytm-rs](https://github.com/grapedjuice/aeri) (hoy aeri), de grapedjuice; ambos son GPL-3.0. Cambian `innertube_dao.dart`, que
recibe la carpeta de caché en vez de pedírsela a Flutter, y `lyrics_dao.dart`, sin
traducción ni letras de la comunidad. Son propios de este
proyecto `catalog_dao.dart`, que reúne los temas de un artista, `lyrics_store.dart`, que guarda las letras, `file_dao.dart`, que guarda canciones y carátulas, y `adts.dart`, que
arma el `.m4a` con los trozos de AAC que entrega YouTube.

No usa una API oficial: puede dejar de funcionar si YouTube cambia algo.
