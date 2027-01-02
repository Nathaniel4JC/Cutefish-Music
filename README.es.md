<p align="center">
  <img src="iconos-svg/app/cutefish-music.svg" alt="Cutefish Music" width="96">
</p>

<h1 align="center">Cutefish Music</h1>

<p align="center">Un reproductor de música nativo para el escritorio Cutefish, con tu biblioteca local y YouTube Music en un solo lugar.</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licencia-GPL--3.0-blue.svg" alt="Licencia: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/versi%C3%B3n-1.0.7-blue.svg" alt="Versión 1.0.7">
  <a href="README.md"><img src="https://img.shields.io/badge/language-english-blue.svg" alt="English"></a>
</p>

![Cutefish Music](docs/screenshots/es/songs.png)

## Qué es

**Cutefish Music** (nombre en clave `cutefish-music`, nombre en el lanzador **Music**) es un reproductor de música de escritorio hecho para Cutefish. Está escrito en C++ con Cutefish Toolkit y se apoya en un servicio en Dart para YouTube Music.

Reúne los archivos de tu computadora y YouTube Music en una sola biblioteca: explora tus álbumes y artistas, busca en YouTube, inicia sesión en tu cuenta de YouTube Music, sigue la letra sincronizada, ajusta el sonido con un ecualizador de nueve bandas y ten tus canciones favoritas a un clic.

## Características

- **Biblioteca local** — añade carpetas o archivos (o arrástralos a la ventana) y explora por Canciones, Álbumes, Artistas, Géneros o Añadidas hace poco. Las carátulas salen de las etiquetas o de la carpeta del álbum, y tus archivos nunca se modifican.
- **Panel de Ajustes** — abre **Music → Ajustes…** en la barra de menús (o **Ctrl+,**) para un panel esmerilado como el del ecualizador. Incluye:
  - Interruptores de **Audio mono**, **Reproducción sin cortes** y **Normalizar el volumen**, aplicados al momento en el motor de audio.
  - **Fundido cruzado**: interruptor de encendido y deslizador de 1 a 5 segundos. Las mismas opciones siguen en **Controles → Fundido cruzado**.
  - **Reproductor de la barra superior**: lo apaga o lo enciende.
  - **YouTube Music**: activa o desactiva la integración e inicia sesión con tu cuenta a través del navegador; tu biblioteca aparece en la barra lateral como **Tu biblioteca**.
  - **Actualizaciones**: consulta GitHub por una versión nueva y la muestra, con un desplegable para preguntar antes de descargar e instalar o hacerlo automáticamente.
- **YouTube Music** — busca canciones, álbumes, artistas y listas, elige entre sugerencias, abre el canal de un artista o reproduce solo las canciones de un artista. Guarda canciones y descárgalas para escucharlas sin conexión. Con la sesión iniciada, todas las peticiones usan tu cuenta y **Tu biblioteca** muestra tus listas, álbumes y canciones que te gustan.
- **Letra sincronizada** — sigue la canción palabra por palabra sobre la carátula desenfocada. Pulsa una línea para saltar a ese punto. En la página de la letra, el panel flotante se centra en la ventana y vuelve a su sitio al cerrarla con el botón de la cabecera o `Escape`.
- **Ecualizador de nueve bandas** — de **62 Hz a 16 kHz**, cada una de **−12 a +12 dB**, con presets incluidos y tus propios **presets guardados**. Se abre desde **Controles → Ecualizador** o **Ctrl+Mayús+E**; se recuerda entre sesiones.
- **Me gusta y Favoritos** — marca el corazón en el panel, la letra, la cabecera del álbum o alongside cada canción, y encuéntralas en **Favoritos** (Ctrl+9).
- **Interfaz nativa de Cutefish** — barra lateral translúcida a todo lo alto con buscador al estilo de Configuración, panel flotante redondeado con desenfoque esmerilado que se despliega al pasar el puntero, botones de cabecera del toolkit, temas claro y oscuro, y los diálogos, menús y desplegables nativos. También respeta la opción **Reducir transparencia** del escritorio: con ella activada, la barra lateral, la barra superior, el panel y los diálogos usan colores lisos del tema en vez de desenfoque y cristal.
- **Panel de reproducción flotante** — en reposo muestra la carátula, los datos y la línea de tiempo; al pasar el puntero aparecen anterior/play/siguiente, el corazón, aleatorio/repetición/silencio y el volumen. Su desenfoque y velo son los mismos que los de los menús contextuales, y se centra suavemente en la página de la letra.
- **Idioma del sistema** — la interfaz sigue el idioma de la sesión de Cutefish (español o inglés; los demás idiomas usan inglés). `CUTEFISH_MUSIC_LANG=es` o `CUTEFISH_MUSIC_LANG=en` lo fuerza.
- **Lo esencial de la reproducción** — cola, aleatorio, repetición, teclas multimedia, MPRIS, menús de la barra superior y del dock, avisos por canción (se pueden apagar), arrastrar y soltar, abrir archivos desde Archivos, instancia única y seguir sonando sin la ventana.
- **Mini reproductor de la barra superior** — el título de la canción abre un panel de cristal con la carátula a la izquierda y los datos, la línea de tiempo y anterior/play/siguiente a la derecha. Clic izquierdo lo abre; clic derecho abre su menú (reproducir/pausar, anterior/siguiente, abrir Music y salir).
- **Listas** — mezcla canciones locales y de YouTube en tus listas; añade varias con Ctrl o Mayús y descarga las de YouTube.
- **Actualizaciones** — se consultan en las versiones de GitHub; una versión nueva se instala desde Ajustes (se descarga el `.deb` y se instala con tu permiso).

## Capturas

| Canciones y panel desplegado | Panel recogido (pasa el puntero para desplegarlo) |
| --- | --- |
| ![Canciones](docs/screenshots/es/songs.png) | ![Panel recogido](docs/screenshots/es/player-collapsed.png) |

| Ajustes | Ecualizador |
| --- | --- |
| ![Ajustes](docs/screenshots/es/settings.png) | ![Ecualizador](docs/screenshots/es/equalizer.png) |

| Me gusta en las filas | Página Favoritos |
| --- | --- |
| ![Me gusta](docs/screenshots/es/likes.png) | ![Favoritos](docs/screenshots/es/favourites.png) |

| Letra | Búsqueda en YouTube Music |
| --- | --- |
| ![Letra](docs/screenshots/es/lyrics.png) | ![YouTube](docs/screenshots/es/youtube.png) |

| Álbumes | Acerca de |
| --- | --- |
| ![Álbumes](docs/screenshots/es/albums.png) | ![Acerca de](docs/screenshots/es/about.png) |

## Instalación

Para Debian 13 con Cutefish en equipos de 64 bits (amd64). Descarga el `.deb` de la [última versión](https://github.com/Nathaniel4JC/Cutefish-Music/releases/latest) e instálalo desde la carpeta donde lo guardaste:

```sh
sudo apt install ./cutefish-music-1.0.7.deb
```

`apt` instala las dependencias que falten. La aplicación aparece en el lanzador como **Music** con el icono de Cutefish Music. Para desinstalarla:

```sh
sudo apt remove cutefish-music
```

Tu biblioteca, listas, descargas y ajustes se conservan. Si usabas el nombre de paquete anterior, este lo reemplaza limpiamente.

## Compilar desde el código

**1. Dependencias.** `cutefish-toolkit` viene del repositorio de Cutefish; en ese escritorio ya está configurado.

```sh
sudo apt install git curl unzip build-essential cmake ninja-build pkg-config \
    cutefish-toolkit libmpv-dev libtag-dev libsqlite3-dev libssl-dev libsecret-1-dev
```

TagLib debe ser 2.0 o posterior.

**2. El SDK de Dart**, para el servicio de YouTube. Solo se necesita al compilar. Si `dart` ya está en tu `PATH`, sáltate este paso.

```sh
mkdir -p ~/.local/opt
curl -Lo /tmp/dart.zip https://storage.googleapis.com/dart-archive/channels/stable/release/latest/sdk/dartsdk-linux-x64-release.zip
unzip -q /tmp/dart.zip -d ~/.local/opt
```

La compilación busca `dart` en `PATH` y en `~/.local/opt/dart-sdk/bin`. También compila sin Dart, solo con música local.

**3. Compilar e instalar** en tu cuenta, sin sudo:

```sh
git clone https://github.com/Nathaniel4JC/Cutefish-Music.git
cd Cutefish-Music
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

Aparece en el lanzador como **Music**. Para actualizar, ejecuta `git pull` y repite los dos últimos comandos.

## Uso

| Para… | Haz esto |
| --- | --- |
| Abrir Ajustes | **Music → Ajustes…** en la barra de menús, o **Ctrl+,** |
| Cambiar el idioma | Sigue el idioma de la sesión de Cutefish; fuérzalo con `CUTEFISH_MUSIC_LANG=es` o `en` |
| Añadir música | El botón + de arriba, Ctrl+O o arrastra carpetas a la ventana |
| Desplegar o recoger el panel | Pasa el puntero por el panel flotante de abajo; en reposo muestra la carátula, los datos y la línea de tiempo |
| Marcar o desmarcar «me gusta» | El corazón del panel (entre Siguiente y la carátula), la letra, la cabecera del álbum (tras Aleatorio) o junto al nombre en cada fila (al pasar el puntero) |
| Ver las que te gustan | **Favoritos** en la barra lateral, debajo de Añadidas hace poco, o Ctrl+9 |
| Ajustar el ecualizador | **Controles → Ecualizador** o Ctrl+Mayús+E: nueve bandas de 62 Hz a 16 kHz, presets, −12 a +12 dB |
| Guardar un preset propio | Mueve las bandas, pulsa **Guardar…** en el ecualizador, escribe un nombre e Intro; queda en el desplegable |
| Cambiar el fundido cruzado | **Ajustes → Fundido cruzado** o **Controles → Fundido cruzado** |
| Ver la letra | Pulsa la carátula del panel o Ctrl+L |
| Saltar a una parte | Pulsa esa línea en la letra |
| Cerrar la letra | El botón de la cabecera o Escape |
| Buscar en YouTube | **Buscar** en la barra lateral o Ctrl+6; elige una sugerencia o pulsa Intro |
| Buscar álbumes, artistas o listas | Los filtros bajo el buscador de YouTube |
| Iniciar sesión en YouTube Music | **Ajustes → YouTube Music → Iniciar sesión…**; entra en el navegador que se abre y tu biblioteca aparece en la barra lateral |
| Escuchar solo a un artista | Doble clic en una canción de los resultados: al terminar, siguen solo las de ese artista. En otra canción, clic derecho → **Reproducir solo este artista** |
| Abrir el canal de un artista | Pulsa su nombre en el panel o en la cabecera del álbum, o clic derecho en una canción → **Ir al artista** |
| Controlarlo desde la barra superior | Pulsa el título junto al reloj para el mini reproductor; clic derecho para un menú corto. Se puede ocultar en Ajustes |
| Buscar en la biblioteca o YouTube | El buscador de arriba de la barra lateral, o Ctrl+F |
| Seguir escuchando sin la ventana | Cierra la ventana con música sonando; vuelve desde la barra superior. Para salir: Ctrl+Q o **Salir** en el menú de la barra superior |
| Abrir un archivo de música | Doble clic en Archivos: se añade a la biblioteca y suena |
| Apagar los avisos por canción | **Controles → Avisar al cambiar de canción** |
| Guardar una canción de YouTube | El botón + de su fila |
| Descargarla para escucharla sin conexión | El botón de nube de su fila |
| Crear una lista o añadir a una | Clic derecho en canciones → **Añadir a la lista** |
| Descargar las canciones de YouTube de una lista | Clic derecho en la lista → **Descargar** |
| Seleccionar varias canciones | Ctrl o Mayús al pulsar |
| Pausar o saltar canciones | Espacio, Ctrl+→ y Ctrl+← |

El icono de cada canción de YouTube muestra su estado: **+** sin guardar, **nube** guardada pero necesita internet, **flecha** descargando, **visto** disponible sin conexión.

### Dónde se guarda

| Qué | Dónde |
| --- | --- |
| Biblioteca, me gusta y listas | `~/.local/share/cutefish-music/biblioteca.db` |
| Descargas de YouTube (.m4a) | `~/.local/share/cutefish-music/descargas` |
| Carátulas y letras | `~/.cache/cutefish-music` |
| Ajustes, presets del ecualizador y estado de la ventana | `~/.config/cutefish/cutefish-music.conf` |
| Sesión de YouTube Music | `~/.local/share/cutefish-music/youtube-cookies.txt` (solo con sesión iniciada) |

## Sobre YouTube

Cutefish Music no está afiliado a YouTube ni a Google y no usa una API oficial, así que la búsqueda o la reproducción pueden fallar cuando YouTube cambia algo. Respeta los derechos de los artistas y los términos de YouTube, que limitan las descargas. Iniciar sesión copia las cookies de tu navegador (Firefox, Chromium, Chrome, Brave, Edge, Vivaldi, Ardia u otros basados en Chromium) después de entrar en music.youtube.com; cerrar sesión borra la copia guardada.

## Sobre la letra

La letra viene de [Unison](https://unison.betterlyrics.org), [LRCLIB](https://lrclib.net) y YouTube Music. Al abrirla se envían el título, el artista, el álbum y la duración —también de las canciones de tu disco—; el archivo y su ruta nunca se envían. Muchos proveedores solo indican cuándo empieza cada línea: en esos casos el avance palabra por palabra es una estimación.

## No está previsto por ahora

**La integración con Spotify no está prevista por ahora.** Su API oficial no permite reproducir canciones completas con cuentas gratuitas ni streaming nativo en aplicaciones de terceros, y la reproducción completa con Premium requeriría un cliente no oficial o controlar la aplicación de Spotify. Queda fuera de alcance por ahora.

## Desarrollo

El proyecto está organizado para que cada parte se pueda leer y cambiar por separado:

- `src/core`: biblioteca y me gusta/listas en SQLite, cola, descargas, modelo del ecualizador, motor de audio con mpv, preferencias (`preferences.*`), actualizaciones (`updater.*`) y cuenta de YouTube con importación de la sesión del navegador (`youtubeauth.*`, `browsercookies.*`); no sabe nada de la interfaz.
- `src/views`: la ventana del toolkit de Cutefish, las páginas, el panel de reproducción flotante (`playerbar.*`), el ecualizador (`equalizerdialog.*`), el panel de Ajustes (`settingsdialog.*`) y el botón de «me gusta».
- `src/i18n.h`, `src/i18n.cpp`, `backend/lib/i18n.dart`: traducciones inglés/español; el idioma sigue al del sistema o a `CUTEFISH_MUSIC_LANG`.
- `backend`: el servicio de YouTube, en Dart, en un proceso aparte; su protocolo está en [backend/README.es.md](backend/README.es.md).
- `src/version.cpp`: nombre, versión y créditos.
- `cutefish-music --version`: imprime el nombre y la versión y sale sin abrir la ventana.
- `packaging/compilar-deb.sh`: compila, prueba y empaqueta el `.deb`.
- `docs/screenshots`: capturas de la interfaz en inglés y español, generadas por las pruebas.

Las pruebas no necesitan pantalla, tarjeta de sonido ni internet, y guardan una captura de cada pantalla en `build/capturas`:

```sh
ctest --test-dir build -j6 --output-on-failure
```

Pasa la suite a español con `CUTEFISH_MUSIC_LANG=es ctest ...`. Esta otra prueba sí busca, reproduce y descarga de YouTube:

```sh
./build/cutefish-music-coretest internet build/cutefish-music-backend
```

### Crear el instalador

```sh
packaging/compilar-deb.sh
```

Compila, pasa las pruebas y deja `build/cutefish-music-<versión>.deb`. La versión sale de `src/version.cpp`. Usa `--sin-pruebas` para saltarte las pruebas.

## Créditos

- **Nathaniel4JC**: Cutefish Music — aplicación, interfaz, Ajustes, actualizaciones, inicio de sesión, ecualizador de nueve bandas, panel flotante, me gusta y Favoritos, READMEs y empaquetado.
- **Ing. Ricardo Escobedo**, Software Escobedo: desarrollo y diseño originales de Apolo Cutefish, sobre los que se construye esta aplicación. Copyright 2026 Ing. Ricardo Escobedo, Software Escobedo.
- **[ytm-rs](https://github.com/grapedjuice/aeri)** (ahora aeri), de [grapedjuice](https://github.com/grapedjuice) y colaboradores: el servicio de YouTube es una adaptación en Dart de su trabajo.
- **Unison** y **LRCLIB**: letras.
- Hecho con Cutefish Toolkit, [mpv](https://mpv.io), [TagLib](https://taglib.org), [SQLite](https://sqlite.org), OpenSSL y libsecret.

## Licencia

[GPL-3.0](LICENSE), la misma de ytm-rs y Apolo Music.
