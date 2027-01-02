cmake_minimum_required(VERSION 3.16)
# La versión se escribe solo en version.cpp.
file(STRINGS src/version.cpp version REGEX "kVersion = ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" version "${version}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/version.cpp)
project(cutefish-music VERSION ${version} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

include(GNUInstallDirs)
include(CTest)
find_package(CutefishToolkit REQUIRED)
# La preferencia del escritorio «Reducir transparencia».
find_package(CutefishClients REQUIRED COMPONENTS appearance)
find_package(PkgConfig REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib>=2.0)
# Para leer las cookies cifradas de los navegadores al iniciar sesión en YouTube.
pkg_check_modules(CRYPTO REQUIRED IMPORTED_TARGET libcrypto)
pkg_check_modules(SECRET REQUIRED IMPORTED_TARGET libsecret-1)

# Modelos y lógica de reproducción. No depende de la interfaz.
add_library(cutefish-music-core STATIC
    src/i18n.cpp
    src/core/backend.cpp
    src/core/browsercookies.cpp
    src/core/catalog.cpp
    src/core/downloads.cpp
    src/core/equalizer.cpp
    src/core/fileopener.cpp
    src/core/instance.cpp
    src/core/library.cpp
    src/core/locallibrary.cpp
    src/core/lyrics.cpp
    src/core/mpris.cpp
    src/core/mpvengine.cpp
    src/core/notifier.cpp
    src/core/onlinecovers.cpp
    src/core/player.cpp
    src/core/preferences.cpp
    src/core/streamingengine.cpp
    src/core/tagreader.cpp
    src/core/updater.cpp
    src/core/youtubeauth.cpp
    src/version.cpp
)
target_include_directories(cutefish-music-core PUBLIC src)
target_link_libraries(cutefish-music-core
    PUBLIC Cutefish::ToolkitBase
    PRIVATE PkgConfig::MPV PkgConfig::TAGLIB PkgConfig::CRYPTO PkgConfig::SECRET SQLite::SQLite3 Threads::Threads)
target_compile_options(cutefish-music-core PRIVATE -Wall -Wextra)

add_library(cutefish-music-ui STATIC
    src/views/aboutdialog.cpp
    src/views/albumpage.cpp
    src/views/browserpage.cpp
    src/views/covergrid.cpp
    src/views/equalizerdialog.cpp
    src/views/glyphs.cpp
    src/views/lyricspage.cpp
    src/views/mainwindow.cpp
    src/views/namedialog.cpp
    src/views/nowplaying.cpp
    src/views/onlinepages.cpp
    src/views/settingsdialog.cpp
    src/views/playerbar.cpp
    src/views/sidebar.cpp
    src/views/suggestionlist.cpp
    src/views/tracktable.cpp
    src/views/transparency.cpp
    src/views/widgets.cpp
)
target_link_libraries(cutefish-music-ui PUBLIC cutefish-music-core Cutefish::Toolkit Cutefish::AppearanceClient)
target_compile_options(cutefish-music-ui PRIVATE -Wall -Wextra)
target_compile_definitions(cutefish-music-ui PRIVATE
    LOGOS_INSTALLED="${CMAKE_INSTALL_FULL_DATADIR}/cutefish-music/logos"
    LOGOS_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/iconos-svg")

add_executable(cutefish-music src/main.cpp)
target_link_libraries(cutefish-music PRIVATE cutefish-music-ui)
target_compile_definitions(cutefish-music PRIVATE
    BACKEND_INSTALLED="${CMAKE_INSTALL_FULL_LIBEXECDIR}/cutefish-music/cutefish-music-backend")

# El servicio de YouTube, en Dart, compilado a un ejecutable que no necesita
# nada más. Sin el SDK la aplicación funciona solo con la música local.
find_program(DART dart HINTS $ENV{HOME}/.local/opt/dart-sdk/bin)
if(DART)
    set(backend ${CMAKE_CURRENT_BINARY_DIR}/cutefish-music-backend)
    file(GLOB_RECURSE backend_sources CONFIGURE_DEPENDS backend/bin/*.dart backend/lib/*.dart)
    add_custom_command(OUTPUT ${backend}
        COMMAND ${DART} pub get --enforce-lockfile
        # Con otro nombre primero: no se puede escribir sobre uno abierto.
        COMMAND ${DART} compile exe bin/cutefish_music_backend.dart -o ${backend}.new
        COMMAND ${CMAKE_COMMAND} -E rename ${backend}.new ${backend}
        DEPENDS ${backend_sources} backend/pubspec.yaml backend/pubspec.lock
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/backend
        COMMENT "Compilando el servicio de YouTube" VERBATIM)
    add_custom_target(youtube-backend ALL DEPENDS ${backend})
    install(PROGRAMS ${backend} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/cutefish-music)
else()
    message(WARNING "No se encontró el SDK de Dart: se compila sin YouTube")
endif()

install(TARGETS cutefish-music RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY iconos-svg/ DESTINATION ${CMAKE_INSTALL_DATADIR}/cutefish-music/logos)
install(FILES iconos-svg/app/cutefish-music.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
# Con la ruta completa: el lanzador no siempre tiene ~/.local/bin en el PATH.
configure_file(data/cutefish-music.desktop.in cutefish-music.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cutefish-music.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    add_test(NAME version COMMAND cutefish-music --version)
    set_tests_properties(version PROPERTIES PASS_REGULAR_EXPRESSION "Music 1\\.0\\.7")

    add_executable(cutefish-music-uitest tests/uitest.cpp tests/samplelibrary.cpp tests/simulatedengine.cpp)
    target_link_libraries(cutefish-music-uitest PRIVATE cutefish-music-ui)
    add_test(NAME ui COMMAND cutefish-music-uitest ${CMAKE_CURRENT_BINARY_DIR}/capturas)

    add_executable(cutefish-music-coretest tests/coretest.cpp)
    target_link_libraries(cutefish-music-coretest PRIVATE cutefish-music-core PkgConfig::TAGLIB SQLite::SQLite3)
    add_test(NAME biblioteca COMMAND cutefish-music-coretest biblioteca)
    add_test(NAME guardadas COMMAND cutefish-music-coretest guardadas)
    add_test(NAME abrir COMMAND cutefish-music-coretest abrir)
    add_test(NAME letra COMMAND cutefish-music-coretest letra)
    add_test(NAME sonido COMMAND cutefish-music-coretest sonido)
    add_test(NAME youtube COMMAND cutefish-music-coretest youtube)
    add_test(NAME ecualizador COMMAND cutefish-music-coretest ecualizador)
    add_test(NAME ajustes COMMAND cutefish-music-coretest ajustes)
endif()
