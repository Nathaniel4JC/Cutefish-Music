<p align="center">
  <img src="iconos-svg/app/cutefish-music.svg" alt="" width="96">
</p>

<h1 align="center">Music</h1>

<p align="center">Nombre clave: <code>cutefish-music</code>. Basado en <a href="https://github.com/RicardoSync/apolo-cutefish">Apolo Cutefish</a>.</p>

<p align="center">Tu música y la de YouTube, en un solo reproductor para Cutefish.</p>

![La lista de canciones](docs/canciones.png)

## Qué es

Un reproductor de música para el escritorio Cutefish, al estilo del iTunes
clásico. Reúne en la misma biblioteca los archivos de tu computadora y las
canciones de YouTube, que puedes escuchar con internet o descargar.

- **Tu música**: lee tus carpetas y la ordena por canciones, álbumes, artistas
  y géneros, con sus carátulas. Tus archivos nunca se modifican.
- **YouTube**: busca canciones, álbumes, artistas y playlists; reproduce, guarda
  y descarga, sin cuenta.
- **Artistas**: entra a su canal y escucha solo sus temas.
- **Letra**: sigue la música palabra por palabra sobre la carátula desenfocada.
- **Listas**: mezclan canciones de tu disco y de YouTube.
- **Ecualizador**: nueve bandas de 62 Hz a 16 kHz (−12 a +12 dB), con presets
  (Plano, Graves, Clásica, Dance, Rock, Agudos…) y tus propios presets guardados,
  en una ventana emergente de cristal esmerilado desde el menú «Controles» o con
  Ctrl+Mayús+E.
- **Controles flotantes**: la barra lateral llega hasta abajo y los controles de
  reproducción flotan sobre el contenido en un panel más redondeado y esmerilado
  que muestra solo la canción y la línea de tiempo hasta que el puntero pasa por
  encima; entonces se despliega con el transporte y el volumen.
- **Me gusta**: marca canciones con el corazón desde el panel de reproducción, la
  página de letra, la cabecera del álbum o en una columna fija junto al nombre en
  las listas (aparece al pasar el puntero); se guarda en la biblioteca y se reúne
  en la página **Favoritos**, debajo de Añadidas hace poco.
- **Barra superior esmerilada**: lo que se desplaza bajo la cabecera se desenfoca
  detrás de ella con el `HeaderBackdrop` del toolkit de Cutefish.
- **Lo de siempre**: aleatorio, repetir, cola, teclas multimedia, arrastrar y
  soltar, tema claro y oscuro.

Esta edición empieza en la versión **0.0.1** y sube el último número con cada
cambio.

## Para quién

Para quien usa Cutefish y quiere una aplicación hecha para su escritorio, no
una página web dentro de una ventana. También para quien tiene su música en
carpetas y completa con YouTube lo que le falta.

## Por qué

[Apolo Music](https://github.com/RicardoSync/Apolo-Music) ya existía para
el teléfono. Music (nombre clave <code>cutefish-music</code>) lleva la misma idea al escritorio: escrita en C++
con el toolkit de Cutefish, y con el mismo servicio de YouTube en Dart.

## Idioma

Esta versión incluye inglés (predeterminado) y español. Para abrirla en
español:

```sh
CUTEFISH_MUSIC_LANG=es cutefish-music
```

También se acepta `APOLO_LANG=es` por compatibilidad.

## Instalar

Para Debian 13 con Cutefish, en computadoras de 64 bits (amd64). Descarga el
`.deb` de la [última versión](https://github.com/RicardoSync/apolo-cutefish/releases/latest)
e instálalo desde la carpeta donde quedó:

```sh
sudo apt install ./cutefish-music-0.0.9.deb
```

`apt` trae lo que falte. Aparece en el lanzador como **Music**. Para
quitarla: `sudo apt remove cutefish-music`; tu biblioteca y tus descargas
se conservan.

Si antes la compilaste en tu usuario, quita esa copia para que el lanzador abra
la del paquete:

```sh
rm -r ~/.local/bin/reproductor ~/.local/libexec/apolo-cutefish \
    ~/.local/share/reproductor/logos \
    ~/.local/share/applications/apolo-cutefish.desktop \
    ~/.local/share/icons/hicolor/scalable/apps/apolo-cutefish.svg
```

## Compilar

**1. Dependencias.** `cutefish-toolkit` viene en el repositorio de Cutefish; si
usas ese escritorio, ya lo tienes configurado.

```sh
sudo apt install git curl unzip build-essential cmake ninja-build pkg-config \
    cutefish-toolkit libmpv-dev libtag-dev libsqlite3-dev
```

TagLib debe ser 2.0 o posterior.

**2. El SDK de Dart**, para la parte de YouTube. Solo se usa al compilar. Si ya
tienes `dart` en el PATH, salta este paso.

```sh
mkdir -p ~/.local/opt
curl -Lo /tmp/dart.zip https://storage.googleapis.com/dart-archive/channels/stable/release/latest/sdk/dartsdk-linux-x64-release.zip
unzip -q /tmp/dart.zip -d ~/.local/opt
```

Sin Dart también se compila, solo con la música local.

**3. Compilar e instalar** en tu usuario, sin sudo:

```sh
git clone https://github.com/RicardoSync/apolo-cutefish.git
cd apolo-cutefish
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

Aparece en el lanzador como **Music**. Tu biblioteca y ajustes antiguos se
trasladan automáticamente en el primer arranque. Para actualizarla, haz
`git pull` y repite los dos últimos comandos.

## Usar

| Para…                                  | Haz esto                                                        |
|----------------------------------------|-----------------------------------------------------------------|
| Añadir música                          | El botón + de arriba, Ctrl+O, o arrastra carpetas a la ventana  |
| Buscar en YouTube                      | «Buscar» en la barra lateral, o Ctrl+6; elige una sugerencia o pulsa Intro |
| Buscar álbumes, artistas o playlists   | Los filtros debajo del buscador de YouTube                      |
| Escuchar solo a un artista             | Doble clic en una canción de la búsqueda: al terminar siguen las suyas. En cualquier otra, clic derecho, «Reproducir solo a este artista» |
| Entrar al canal de un artista          | Clic en su nombre en el panel de abajo, o clic derecho en una canción, «Ir al artista» |
| Controlarla desde la barra superior    | Clic en el título de la canción, junto al reloj; con clic derecho, un menú corto. También en el menú del dock |
| Seguir oyendo sin la ventana           | Ciérrala con la música sonando; vuelve desde la barra superior. Para salir: Ctrl+Q, o «Salir» con clic derecho en la barra |
| Abrir un archivo de música             | Doble clic en Archivos: se añade a la biblioteca y suena        |
| Apagar los avisos de cada canción      | Menú «Controles», «Avisar al cambiar de canción»                |
| Ajustar el ecualizador                 | Menú «Controles», «Ecualizador» o Ctrl+Mayús+E: nueve bandas de 62 Hz a 16 kHz, presets, de −12 a +12 dB |
| Ver la letra                           | Clic en la carátula del panel de abajo, o Ctrl+L                |
| Saltar a una parte de la canción       | Clic en esa línea de la letra                                   |
| Guardar una canción de YouTube         | El botón + de su fila                                           |
| Descargarla para oírla sin internet    | La nube de su fila                                              |
| Crear una lista o añadir a ella        | Clic derecho en las canciones, «Añadir a la lista»              |
| Descargar lo de YouTube de una lista   | Clic derecho en la lista, «Descargar»                           |
| Elegir varias canciones                | Ctrl o Mayús al hacer clic                                      |
| Pausar o cambiar de canción            | Espacio, Ctrl+→ y Ctrl+←                                        |

El icono de cada canción de YouTube dice cómo está: **+** sin guardar, **nube**
guardada pero necesita internet, **flecha** descargándose y **palomita**
disponible sin conexión.

![Los álbumes](docs/albumes.png)

### Dónde se guarda

| Qué                          | Dónde                                         |
|------------------------------|-----------------------------------------------|
| Biblioteca y listas          | `~/.local/share/cutefish-music/biblioteca.db` |
| Descargas de YouTube (.m4a)  | `~/.local/share/cutefish-music/descargas`     |
| Carátulas y letras           | `~/.cache/cutefish-music`                     |

## Sobre YouTube

Music no está afiliada a YouTube ni a Google y no usa una API oficial,
así que la búsqueda o la reproducción pueden fallar cuando YouTube cambie algo.
Respeta los derechos de los artistas y las condiciones de YouTube, que limitan
las descargas.

## Sobre las letras

Vienen de [Unison](https://unison.betterlyrics.org),
[LRCLIB](https://lrclib.net) y YouTube Music. Al abrir la letra se les envían el
título, el artista, el álbum y la duración de la canción, también si es de tu
disco; nunca el archivo ni su ruta. Muchas solo dicen cuándo empieza cada línea:
ahí el avance por palabras es una estimación.

## No está previsto por ahora

**La integración con Spotify no está prevista por ahora.** La API oficial de
Spotify no permite reproducir canciones completas en cuentas gratuitas ni
transmitir de forma nativa en aplicaciones de terceros, y la reproducción
completa con Premium exigiría un cliente no oficial o controlar la aplicación
de Spotify aparte. Por eso queda fuera de alcance por ahora.

## Desarrollo

- `src/core`: biblioteca, cola, descargas y motor de sonido; no conoce la interfaz.
- `src/views`: la ventana y sus páginas.
- `backend`: el servicio de YouTube, en Dart, que corre en un proceso aparte;
  su protocolo está en [backend/README.md](backend/README.md).
- `src/version.cpp`: nombre, versión y créditos (versión 0.0.x, sube con cada cambio).
- `src/core/equalizer.*` y `src/views/equalizerdialog.*`: ecualizador de nueve bandas (filtros `lavfi` de mpv), presets y su ventana emergente.
- `src/views/playerbar.*`: panel flotante de reproducción con esquinas redondeadas sobre el contenido.

Las pruebas no necesitan pantalla, tarjeta de sonido ni internet, y dejan una
captura de cada pantalla en `build/capturas`:

```sh
ctest --test-dir build -j6 --output-on-failure
```

Esta otra busca, reproduce y descarga de YouTube de verdad:

```sh
./build/cutefish-music-coretest internet build/cutefish-music-backend
```

### Crear el instalador

```sh
packaging/compilar-deb.sh
```

Compila, pasa las pruebas y deja `build/cutefish-music-<versión>.deb`. La
versión sale de `src/version.cpp`. Con `--sin-pruebas` va más rápido.

Falta por hacer: inicio con recomendaciones y radio.

## Créditos

- **[ytm-rs](https://github.com/grapedjuice/aeri)**, hoy llamado aeri, de
  [grapedjuice](https://github.com/grapedjuice) y sus colaboradores: el servicio
  de YouTube es una adaptación a Dart de su trabajo. Sin ese proyecto, esta parte
  no existiría.
- **Ing. Ricardo Escobedo**, Software Escobedo: desarrollo y diseño originales de Apolo Cutefish.
- **Nathaniel4JC**: esta edición (traducción al inglés, cambio de nombre a Music, ecualizador de nueve bandas con presets, panel de controles flotante y página Acerca de).
- **Unison** y **LRCLIB**: las letras.
- Hecha con Cutefish Toolkit, [mpv](https://mpv.io),
  [TagLib](https://taglib.org) y [SQLite](https://sqlite.org).

## Licencia

[GPL-3.0](LICENSE), la misma de ytm-rs y Apolo Music.
