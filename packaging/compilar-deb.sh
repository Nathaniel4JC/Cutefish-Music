#!/usr/bin/env bash
# Compila Apolo Cutefish y crea el instalador:
#   build/apolo-music-cutefish-<versión>.deb
#
# Uso: packaging/compilar-deb.sh [--sin-pruebas]
#
# No necesita sudo. La versión sale de src/version.cpp.
set -euo pipefail

package=apolo-music-cutefish
maintainer="Ing. Ricardo Escobedo <RicardoSync@users.noreply.github.com>"
homepage="https://github.com/RicardoSync/apolo-cutefish"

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
backend=$stage/usr/libexec/apolo-cutefish/apolo-backend
[[ -x $backend ]] || fail "la compilación no incluyó el servicio de YouTube"
# El servicio en Dart no se toca: strip le quitaría el programa que lleva dentro.
strip --strip-unneeded --remove-section=.comment --remove-section=.note "$stage/usr/bin/reproductor"

mkdir -p "$doc"
cat > "$doc/copyright" <<END
Apolo Cutefish
$homepage

Copyright: 2026 Ing. Ricardo Escobedo, Software Escobedo
Licencia: GPL-3.0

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

  * Versión $version. Los cambios están en:
    $homepage/releases

 -- $maintainer  $(LC_ALL=C date -R -u -d "@$date")
END
gzip -9n "$doc/licencias-dart.txt" "$doc/changelog"

step "Buscando las dependencias"
# dpkg-shlibdeps mira qué librerías usan los programas y qué paquetes las traen.
mkdir -p "$work/debian" "$stage/DEBIAN"
printf 'Source: %s\n\nPackage: %s\nArchitecture: any\n' "$package" "$package" > "$work/debian/control"
libraries=$(cd "$work" && dpkg-shlibdeps -O -e"$stage/usr/bin/reproductor" -e"$backend" \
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
Section: sound
Priority: optional
Homepage: $homepage
Description: Reproductor de música local y de YouTube para Cutefish
 Apolo Cutefish reúne en una misma biblioteca la música de tu computadora y
 la de YouTube, que puedes escuchar con internet o descargar. Muestra la letra
 al ritmo de la canción, y tiene listas, álbumes, artistas, cola y teclas
 multimedia.
END
(cd "$stage" && find usr -type f -print0 | sort -z | xargs -0 md5sum) > "$stage/DEBIAN/md5sums"
chmod 644 "$stage/DEBIAN/"*

step "Creando el instalador"
dpkg-deb --root-owner-group --build "$stage" "$output"
echo
echo "Listo: $output"
echo "Instálalo con: sudo apt install \"$output\""
