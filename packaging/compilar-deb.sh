#!/usr/bin/env bash
# Compila Music (cutefish-music) y crea el instalador:
#   build/cutefish-music-<versión>.deb
#
# Uso: packaging/compilar-deb.sh [--sin-pruebas]
#
# No necesita sudo. La versión sale de src/version.cpp.
set -euo pipefail

package=cutefish-music
maintainer="Nathaniel4JC <nathaniel4jc@users.noreply.github.com>"
homepage="https://github.com/Nathaniel4JC/Cutefish-Music"

fail() { echo "Error: $*" >&2; exit 1; }
step() { echo; echo "==> $*"; }

tests=yes
case "${1:-}" in
    "") ;;
    --sin-pruebas) tests=no ;;
    -h|--help) sed -n '2,8s/^# \{0,1\}//p' "$0"; exit ;;
    *) fail "opción desconocida: $1 (mira --help)" ;;
esac

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"
version=$(sed -n 's/.*kVersion = "\([0-9.]*\)".*/\1/p' src/version.cpp)
[[ -n $version ]] || fail "no encuentro la versión en src/version.cpp"
arch=$(dpkg --print-architecture)
build=$root/build/deb
output=$root/build/$package-$version.deb

step "Comprobando lo necesario para compilar"
missing=()
for name in build-essential cmake ninja-build pkg-config python3 cutefish-toolkit \
            libmpv-dev libtag-dev libsqlite3-dev; do
    [[ $(dpkg-query -W -f='${db:Status-Status}' "$name" 2>/dev/null) == installed ]] || missing+=("$name")
done
((${#missing[@]} == 0)) || fail "faltan paquetes. Instálalos con:
  sudo apt install ${missing[*]}"
dart=$(command -v dart || true)
[[ -n $dart ]] || dart=$HOME/.local/opt/dart-sdk/bin/dart
[[ -x $dart ]] || fail "falta el SDK de Dart; el README explica cómo instalarlo"
sdk=$(dirname "$(dirname "$(readlink -f "$dart")")")

step "Compilando la versión $version"
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_INSTALL_PREFIX=/usr -DDART="$dart" -DBUILD_TESTING=ON
cmake --build "$build"

if [[ $tests == yes ]]; then
    step "Pasando las pruebas"
    ctest --test-dir "$build" -j6 --output-on-failure
fi

step "Reuniendo los archivos"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
stage=$work/paquete
doc=$stage/usr/share/doc/$package
DESTDIR=$stage cmake --install "$build" >/dev/null
backend=$stage/usr/libexec/cutefish-music/cutefish-music-backend
[[ -x $backend ]] || fail "la compilación no incluyó el servicio de YouTube"
# El servicio en Dart no se toca: strip le quitaría el programa que lleva dentro.
strip --strip-unneeded --remove-section=.comment --remove-section=.note "$stage/usr/bin/cutefish-music"

mkdir -p "$doc"
cat > "$doc/copyright" <<END
Music (cutefish-music)
$homepage

Basado en Apolo Cutefish, de Ing. Ricardo Escobedo, Software Escobedo.
Copyright: 2026 Ing. Ricardo Escobedo, Software Escobedo
Licencia: GPL-3.0

Edición de Nathaniel4JC: interfaz en inglés, nombre Music, ecualizador de
nueve bandas con presets propios, panel flotante más redondeado que se despliega
al pasar el puntero y desenfoca el fondo, canciones con «me gusta», barra
superior esmerilada, ecualizador con cristal esmerilado, página Favoritos y
página Acerca de.

El servicio de YouTube es una adaptación a Dart de ytm-rs (hoy aeri), de
grapedjuice y sus colaboradores, también GPL-3.0:
https://github.com/grapedjuice/aeri

El texto completo de la licencia está en /usr/share/common-licenses/GPL-3.
Las licencias de Dart y sus librerías, incluidas en el servicio, están en
licencias-dart.txt.gz, en esta misma carpeta.
END
{
    printf '==== Dart SDK ====\n\n'
    cat "$sdk/LICENSE"
    python3 - backend/.dart_tool/package_config.json <<'END'
import json, pathlib, sys, urllib.parse
for package in json.load(open(sys.argv[1]))["packages"]:
    root = urllib.parse.urlparse(package["rootUri"])
    if root.scheme == "file":
        text = (pathlib.Path(urllib.parse.unquote(root.path)) / "LICENSE").read_text()
        print(f"\n==== {package['name']} ====\n\n{text}")
END
} > "$doc/licencias-dart.txt"
date=$(git log -1 --format=%ct 2>/dev/null || date +%s)
export SOURCE_DATE_EPOCH=$date
cat > "$doc/changelog" <<END
$package ($version) stable; urgency=medium

  * Versión $version. El panel de reproducción flotante usa ahora el mismo
    desenfoque y velo que los menús contextuales: sigma 4 y saturación 2, con
    velo blanco esmerilado en claro y gris en oscuro. Interfaz en inglés por
    defecto (CUTEFISH_MUSIC_LANG=es para
    español), ecualizador de nueve bandas con presets y atajo Ctrl+Mayús+E,
    fundido cruzado en Controles (desactivado o 1–5 segundos), buscador en la
    barra lateral al estilo de Configuración, mini reproductor de la barra
    superior con carátula y controles rediseñado, opción --version, barra lateral
    a todo lo alto, panel de reproducción flotante que se recoge y despliega al
    pasar el puntero, barra superior esmerilada al desplazar el contenido,
    desenfoque tras el panel de reproducción y el ecualizador, presets propios
    guardables desde el ecualizador, canciones con «me gusta» desde el panel, la
    letra, el álbum y las filas (en un sitio uniforme), página Favoritos en la
    barra lateral, panel centrado suavemente en la página de letra, botones de
    cabecera del toolkit de Cutefish, página Acerca de actualizada, nota de que
    Spotify no está previsto por ahora y documentación con capturas nuevas. Los
    cambios están en: $homepage/releases

 -- $maintainer  $(LC_ALL=C date -R -u -d "@$date")
END
gzip -9n "$doc/licencias-dart.txt" "$doc/changelog"

step "Buscando las dependencias"
# dpkg-shlibdeps mira qué librerías usan los programas y qué paquetes las traen.
mkdir -p "$work/debian" "$stage/DEBIAN"
printf 'Source: %s\n\nPackage: %s\nArchitecture: any\n' "$package" "$package" > "$work/debian/control"
libraries=$(cd "$work" && dpkg-shlibdeps -O -e"$stage/usr/bin/cutefish-music" -e"$backend" \
    | sed -n 's/^shlibs:Depends=//p')
[[ $libraries == *cutefish-toolkit* && $libraries == *libmpv* ]] || fail "dependencias incompletas: $libraries"

chmod -R u=rwX,go=rX "$stage"
cat > "$stage/DEBIAN/control" <<END
Package: $package
Version: $version
Architecture: $arch
Maintainer: $maintainer
Installed-Size: $(du -sk --exclude=DEBIAN "$stage" | cut -f1)
Depends: $libraries, ca-certificates, hicolor-icon-theme
Recommends: cutefish-desktop
Conflicts: apolo-music-cutefish
Replaces: apolo-music-cutefish
Section: sound
Priority: optional
Homepage: $homepage
Description: Native music player for Cutefish with YouTube Music integration
 Music brings together the music on your computer and YouTube songs in one
 library, to listen with an internet connection or download for offline use.
 It displays synced lyrics, includes a nine-band equalizer (62 Hz to 16 kHz) with
 presets, saved custom presets and a Ctrl+Shift+E shortcut, a crossfade option
 (off or 1-5 seconds) under Controls, a sidebar search styled like Settings, a
 compact top-bar mini player with album art and controls, a more rounded floating
 playback panel that expands on hover and frosted glass behind it and the
 equalizer, likes for songs (from the playback panel, lyrics, album header and
 song rows) collected in a Favourites page, toolkit header buttons, a frosted top
 bar that blurs content scrolling beneath it, a --version option, and has
 playlists, albums, artists, a queue and multimedia keys. English interface by
 default; set CUTEFISH_MUSIC_LANG=es for Spanish.
END
(cd "$stage" && find usr -type f -print0 | sort -z | xargs -0 md5sum) > "$stage/DEBIAN/md5sums"
chmod 644 "$stage/DEBIAN/"*

step "Creando el instalador"
dpkg-deb --root-owner-group --build "$stage" "$output"
echo
echo "Listo: $output"
echo "Instálalo con: sudo apt install \"$output\""
