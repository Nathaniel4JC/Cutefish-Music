<p align="center">
  <img src="iconos-svg/app/cutefish-music.svg" alt="Cutefish Music" width="96">
</p>

<h1 align="center">Cutefish Music</h1>

<p align="center">Un reproductor de música nativo para el escritorio Cutefish, con tu biblioteca local y YouTube Music en un solo lugar.</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licencia-GPL--3.0-blue.svg" alt="Licencia: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/versi%C3%B3n-0.0.14-blue.svg" alt="Versión 0.0.14">
  <a href="README.md"><img src="https://img.shields.io/badge/language-english-blue.svg" alt="English"></a>
</p>

![Cutefish Music](docs/screenshots/es/songs.png)

## Qué es

**Cutefish Music** (nombre clave `cutefish-music`, nombre en el lanzador **Music**) es un reproductor de música de escritorio hecho para Cutefish. Está escrito en C++ con el toolkit de Cutefish y respaldado por un servicio en Dart para YouTube Music.

Reúne en una sola biblioteca los archivos de tu computadora y la música de YouTube, al estilo del iTunes clásico: explora tus álbumes y artistas, busca en YouTube sin cuenta, sigue la letra sincronizada, ajusta el sonido con un ecualizador de nueve bandas y ten tus canciones favoritas a un clic.

## Funciones

- **Biblioteca local** — añade carpetas o archivos sueltos (o arrástralos a la ventana) y explora por Canciones, Álbumes, Artistas, Géneros o Añadidas hace poco. Las carátulas salen de las etiquetas o de la carpeta del álbum, y tus archivos de audio nunca se modifican.
- **Integración con YouTube Music** — busca canciones, álbumes, artistas y playlists, elige entre las sugerencias, entra al canal de un artista o escucha solo sus temas. Guarda canciones en la biblioteca y descárgalas para oírlas sin internet, sin cuenta.
- **Letra sincronizada** — sigue la canción palabra por palabra sobre la carátula desenfocada, con resaltado palabra a palabra cuando hay tiempos. Haz clic en cualquier línea para saltar a ese punto. En la página de letra el panel flotante de reproducción se desliza al centro de la ventana y vuelve a su sitio al cerrar la letra con el botón de la cabecera o con `Escape`.
- **Ecualizador de nueve bandas** — nueve bandas de **62 Hz a 16 kHz**, cada una de **−12 a +12 dB**, con presets de fábrica (Plano, Graves, Clásica, Dance, Rock, Agudos, Pop, Jazz, Voz, Electrónica, Acústica…) y tus propios **presets guardados** desde el mismo ecualizador. Ábrelo desde **Controles → Ecualizador** o con **Ctrl+Mayús+E**; los ajustes se recuerdan entre sesiones.
- **Fundido cruzado** — elige **Controles → Fundido cruzado** y escoge Desactivado o de 1 a 5 segundos en su submenú para bajar el final de cada canción y subir el principio de la siguiente. La duración elegida se recuerda entre sesiones.
- **Me gusta y Favoritos** — marca canciones con el corazón desde el panel de reproducción, la página de letra, la cabecera del álbum o lista después de Aleatorio, o en una columna fija junto al nombre en las listas (aparece al pasar el puntero por la fila). Los «me gusta» se guardan en la biblioteca y se reúnen en la página **Favoritos** de la barra lateral, debajo de Añadidas hace poco. También puedes abrir Favoritos con **Ctrl+9**.
- **Interfaz nativa de Cutefish** — barra lateral translúcida a todo lo alto con un buscador al estilo de Configuración, panel flotante de reproducción con esquinas redondeadas y cristal esmerilado que se despliega suavemente al pasar el puntero, botones de cabecera basados en `HeaderButton` y `NavigationButtons` del toolkit, temas claro y oscuro, y diálogos, menús y desplegables nativos del toolkit.
- **Panel flotante de reproducción** — en reposo muestra solo la carátula, los datos de la canción y la línea de tiempo; al pasar el puntero se despliega con anterior/reproducir/siguiente, el botón de me gusta, aleatorio/repetir/silenciar y el volumen. El desenfoque y las esquinas redondeadas son concéntricos con el panel interior, y en la página de letra se centra suavemente en la ventana.
- **Barra superior esmerilada** — lo que se desplaza por debajo de la cabecera se desenfoca y aparece detrás de ella con el `HeaderBackdrop` del toolkit.
- **Lo esencial de la reproducción** — cola, aleatorio, repetir, teclas multimedia, MPRIS, menús de la barra superior y del dock, avisos por canción (se pueden apagar), arrastrar y soltar, abrir archivos de música desde Archivos, una sola instancia y seguir escuchando sin la ventana.
- **Mini reproductor en la barra superior** — el título de la canción en la barra abre un panel compacto de cristal con la carátula a la izquierda y los datos, la línea de tiempo y los controles anterior/reproducir/siguiente a la derecha. El clic izquierdo abre el mini reproductor; el clic derecho abre su menú contextual (reproducir/pausar, anterior/siguiente, abrir Music y salir).
- **Listas** — mezcla canciones locales y de YouTube en tus propias listas; elige varias con Ctrl o Mayús y descarga las canciones de YouTube de una lista.
- **Inglés y español** — el inglés es el idioma predeterminado; la interfaz original en español está disponible con `CUTEFISH_MUSIC_LANG=es`.

## Capturas

| Canciones y panel desplegado | Panel compacto (se despliega al pasar el puntero) |
| --- | --- |
| ![Canciones](docs/screenshots/es/songs.png) | ![Panel compacto](docs/screenshots/es/player-collapsed.png) |

| Ecualizador | Guardar un preset propio |
| --- | --- |
| ![Ecualizador](docs/screenshots/es/equalizer.png) | ![Guardar preset](docs/screenshots/es/equalizer-save.png) |

| Me gusta en las filas | Página Favoritos |
| --- | --- |
| ![Me gusta](docs/screenshots/es/likes.png) | ![Favoritos](docs/screenshots/es/favourites.png) |

| Letra | Búsqueda en YouTube Music |
| --- | --- |
| ![Letra](docs/screenshots/es/lyrics.png) | ![YouTube](docs/screenshots/es/youtube.png) |

| Álbumes | Álbum con Reproducir, Aleatorio y Me gusta |
| --- | --- |
| ![Álbumes](docs/screenshots/es/albums.png) | ![Álbum](docs/screenshots/es/album.png) |

| Acerca de | Tema oscuro |
| --- | --- |
| ![Acerca de](docs/screenshots/es/about.png) | ![Tema oscuro](docs/screenshots/es/dark.png) |

## Instalar

Para Debian 13 con Cutefish en computadoras de 64 bits (amd64). Descarga el `.deb` de la [última versión](https://github.com/Nathaniel4JC/Cutefish-Music/releases/latest) e instálalo desde la carpeta donde quedó:

```sh
sudo apt install ./cutefish-music-0.0.14.deb
```

`apt` instala lo que falte. La aplicación aparece en el lanzador como **Music** con el icono de Cutefish Music. Para desinstalarla:

```sh
sudo apt remove cutefish-music
```

Tu biblioteca, listas, descargas y ajustes se conservan. El paquete declara `Conflicts`/`Replaces` contra `apolo-music-cutefish`, así que instalar esta versión reemplaza limpiamente el paquete anterior.

## Compilar

**1. Dependencias.** `cutefish-toolkit` viene en el repositorio de Cutefish; si usas ese escritorio, ya lo tienes configurado.

```sh
sudo apt install git curl unzip build-essential cmake ninja-build pkg-config \
    cutefish-toolkit libmpv-dev libtag-dev libsqlite3-dev
```

TagLib debe ser 2.0 o posterior.

**2. El SDK de Dart**, para el servicio de YouTube. Solo se usa al compilar. Si ya tienes `dart` en el `PATH`, salta este paso.

```sh
mkdir -p ~/.local/opt
curl -Lo /tmp/dart.zip https://storage.googleapis.com/dart-archive/channels/stable/release/latest/sdk/dartsdk-linux-x64-release.zip
unzip -q /tmp/dart.zip -d ~/.local/opt
```

Sin Dart también se compila, solo con música local.

**3. Compilar e instalar** en tu usuario, sin sudo:

```sh
git clone https://github.com/Nathaniel4JC/Cutefish-Music.git
cd Cutefish-Music
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

Aparece en el lanzador como **Music**. Para actualizarla, haz `git pull` y repite los dos últimos comandos.

## Usar

| Para… | Haz esto |
| --- | --- |
| Añadir música | El botón + de arriba, Ctrl+O, o arrastra carpetas a la ventana |
| Desplegar o recoger el panel | Pasa el puntero sobre el panel flotante de abajo; en reposo muestra la carátula, los datos y la línea de tiempo |
| Marcar o desmarcar una canción con me gusta | El corazón del panel (entre Siguiente y la carátula), la página de letra, la cabecera de un álbum o lista (después de Aleatorio), o junto al nombre en una fila (aparece al pasar el puntero) |
| Ver las canciones favoritas | **Favoritos** en la barra lateral, debajo de Añadidas hace poco, o Ctrl+9 |
| Ajustar el ecualizador | **Controles → Ecualizador** o Ctrl+Mayús+E: nueve bandas de 62 Hz a 16 kHz, presets, de −12 a +12 dB |
| Guardar un preset propio | Mueve las bandas, pulsa **Guardar…** en el ecualizador, escribe un nombre y pulsa Intro; queda en el desplegable de presets |
| Ver la letra | Clic en la carátula del panel, o Ctrl+L |
| Saltar a una parte de la canción | Clic en esa línea de la letra |
| Cerrar la letra | El botón de flecha arriba a la derecha, o Escape |
| Buscar en YouTube | **Buscar** en la barra lateral, o Ctrl+6; elige una sugerencia o pulsa Intro |
| Buscar álbumes, artistas o playlists | Los filtros debajo del buscador de YouTube |
| Escuchar solo a un artista | Doble clic en una canción de la búsqueda: al terminar siguen solo sus temas. En cualquier otra, clic derecho → **Reproducir solo a este artista** |
| Entrar al canal de un artista | Clic en su nombre en el panel o en la cabecera del álbum, o clic derecho en una canción → **Ir al artista** |
| Controlarla desde la barra superior | Clic en el título de la canción, junto al reloj, para el mini reproductor; con clic derecho, un menú corto. También en el menú del dock |
| Fundir canciones | **Controles → Fundido cruzado**, y elige Desactivado o de 1 a 5 segundos |
| Buscar en la biblioteca o YouTube | El buscador al principio de la barra lateral, o Ctrl+F |
| Seguir oyendo sin la ventana | Cierra la ventana con la música sonando; vuelve desde la barra superior. Para salir: Ctrl+Q, o **Salir** con clic derecho en la barra |
| Abrir un archivo de música | Doble clic en Archivos: se añade a la biblioteca y suena |
| Apagar los avisos de cada canción | **Controles → Avisar al cambiar de canción** |
| Guardar una canción de YouTube | El botón + de su fila |
| Descargarla para oírla sin internet | La nube de su fila |
| Crear una lista o añadir a ella | Clic derecho en las canciones → **Añadir a la lista** |
| Descargar lo de YouTube de una lista | Clic derecho en la lista → **Descargar** |
| Elegir varias canciones | Ctrl o Mayús al hacer clic |
| Pausar o cambiar de canción | Espacio, Ctrl+→ y Ctrl+← |

El icono de cada canción de YouTube dice cómo está: **+** sin guardar, **nube** guardada pero necesita internet, **flecha** descargándose y **palomita** disponible sin conexión.

### Dónde se guarda

| Qué | Dónde |
| --- | --- |
| Biblioteca, me gusta y listas | `~/.local/share/cutefish-music/biblioteca.db` |
| Descargas de YouTube (.m4a) | `~/.local/share/cutefish-music/descargas` |
| Carátulas y letras | `~/.cache/cutefish-music` |
| Ajustes, presets del ecualizador y estado de la ventana | `~/.config/cutefish/cutefish-music` |

## Sobre YouTube

Cutefish Music no está afiliada a YouTube ni a Google y no usa una API oficial, así que la búsqueda o la reproducción pueden fallar cuando YouTube cambie algo. Respeta los derechos de los artistas y las condiciones de YouTube, que limitan las descargas.

## Sobre las letras

Las letras vienen de [Unison](https://unison.betterlyrics.org), [LRCLIB](https://lrclib.net) y YouTube Music. Al abrir la letra se les envían el título, el artista, el álbum y la duración de la canción, también si es de tu disco; nunca el archivo ni su ruta. Muchas solo dicen cuándo empieza cada línea: ahí el avance por palabras es una estimación.

## No está previsto por ahora

**La integración con Spotify no está prevista por ahora.** La API oficial de Spotify no permite reproducir canciones completas en cuentas gratuitas ni transmitir de forma nativa en aplicaciones de terceros, y la reproducción completa con Premium exigiría un cliente no oficial o controlar la aplicación de Spotify aparte. Por eso queda fuera de alcance por ahora.

## Desarrollo

- `src/core`: biblioteca y me gusta/listas en SQLite, cola, descargas, modelo del ecualizador y motor de sonido vía mpv; no conoce la interfaz.
- `src/views`: la ventana con el toolkit de Cutefish, páginas, panel flotante de reproducción (`playerbar.*`), ventana del ecualizador (`equalizerdialog.*`) y botón de me gusta.
- `src/i18n.h`, `src/i18n.cpp`, `backend/lib/i18n.dart`: traducciones inglés/español (`CUTEFISH_MUSIC_LANG`).
- `backend`: el servicio de YouTube, en Dart, en un proceso aparte; su protocolo está en [backend/README.md](backend/README.md).
- `src/version.cpp`: nombre, versión y créditos (versión `0.0.x`, sube con cada cambio).
- `cutefish-music --version`: muestra el nombre y la versión y sale sin abrir la ventana.
- `packaging/compilar-deb.sh`: compila, prueba y empaqueta el `.deb`.
- `docs/screenshots`: capturas en inglés y español, generadas por la suite de pruebas.

Las pruebas no necesitan pantalla, tarjeta de sonido ni internet, y dejan una captura de cada pantalla en `build/capturas`:

```sh
ctest --test-dir build -j6 --output-on-failure
```

Para correrla en español: `CUTEFISH_MUSIC_LANG=es ctest ...`. Esta otra prueba busca, reproduce y descarga de YouTube de verdad:

```sh
./build/cutefish-music-coretest internet build/cutefish-music-backend
```

### Crear el instalador

```sh
packaging/compilar-deb.sh
```

Compila, pasa las pruebas y deja `build/cutefish-music-<versión>.deb`. La versión sale de `src/version.cpp`. Con `--sin-pruebas` se saltan las pruebas.

## Créditos

- **[ytm-rs](https://github.com/grapedjuice/aeri)** (hoy aeri), de [grapedjuice](https://github.com/grapedjuice) y sus colaboradores: el servicio de YouTube es una adaptación a Dart de su trabajo. Sin ese proyecto, esta parte no existiría.
- **Ing. Ricardo Escobedo**, Software Escobedo: desarrollo y diseño originales de Apolo Cutefish, en los que se basa esta edición.
- **Nathaniel4JC**: esta edición — traducción al inglés, cambio de nombre a Music, ecualizador de nueve bandas con presets de fábrica y propios, panel flotante esmerilado, me gusta y página Favoritos, barra superior esmerilada, botones de cabecera del toolkit y página Acerca de.
- **Unison** y **LRCLIB**: las letras.
- Hecha con Cutefish Toolkit, [mpv](https://mpv.io), [TagLib](https://taglib.org) y [SQLite](https://sqlite.org).
- Traducción al inglés, cambio de nombre a Music, ecualizador, me gusta, pulido de interfaz y página Acerca de: contribución asistida por IA a partir de los textos originales en español.

## Licencia

[GPL-3.0](LICENSE), la misma de ytm-rs y Apolo Music.
