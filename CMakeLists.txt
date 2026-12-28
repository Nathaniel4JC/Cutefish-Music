cmake_minimum_required(VERSION 3.16)
# La versión se escribe solo en version.cpp.
file(STRINGS src/version.cpp version REGEX "kVersion = ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" version "${version}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/version.cpp)
project(reproductor VERSION ${version} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

include(GNUInstallDirs)
include(CTest)
find_package(CutefishToolkit REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib>=2.0)

# Modelos y lógica de reproducción. No depende de la interfaz.
add_library(reproductor-core STATIC
    src/core/backend.cpp
    src/core/catalog.cpp
    src/core/downloads.cpp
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
    src/core/streamingengine.cpp
    src/core/tagreader.cpp
    src/version.cpp
)
target_include_directories(reproductor-core PUBLIC src)
target_link_libraries(reproductor-core
    PUBLIC Cutefish::ToolkitBase
    PRIVATE PkgConfig::MPV PkgConfig::TAGLIB SQLite::SQLite3 Threads::Threads)
target_compile_options(reproductor-core PRIVATE -Wall -Wextra)

add_library(reproductor-ui STATIC
    src/views/aboutdialog.cpp
    src/views/albumpage.cpp
    src/views/browserpage.cpp
    src/views/covergrid.cpp
    src/views/glyphs.cpp
    src/views/lyricspage.cpp
    src/views/mainwindow.cpp
    src/views/namedialog.cpp
    src/views/nowplaying.cpp
    src/views/onlinepages.cpp
    src/views/playerbar.cpp
    src/views/sidebar.cpp
    src/views/suggestionlist.cpp
    src/views/tracktable.cpp
    src/views/widgets.cpp
)
target_link_libraries(reproductor-ui PUBLIC reproductor-core Cutefish::Toolkit)
target_compile_options(reproductor-ui PRIVATE -Wall -Wextra)
target_compile_definitions(reproductor-ui PRIVATE
    LOGOS_INSTALLED="${CMAKE_INSTALL_FULL_DATADIR}/reproductor/logos"
    LOGOS_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/iconos-svg")

add_executable(reproductor src/main.cpp)
target_link_libraries(reproductor PRIVATE reproductor-ui)
target_compile_definitions(reproductor PRIVATE
    BACKEND_INSTALLED="${CMAKE_INSTALL_FULL_LIBEXECDIR}/apolo-cutefish/apolo-backend")

# El servicio de YouTube, en Dart, compilado a un ejecutable que no necesita
# nada más. Sin el SDK la aplicación funciona solo con la música local.
find_program(DART dart HINTS $ENV{HOME}/.local/opt/dart-sdk/bin)
if(DART)
    set(backend ${CMAKE_CURRENT_BINARY_DIR}/apolo-backend)
    file(GLOB_RECURSE backend_sources CONFIGURE_DEPENDS backend/bin/*.dart backend/lib/*.dart)
    add_custom_command(OUTPUT ${backend}
        COMMAND ${DART} pub get --enforce-lockfile
        # Con otro nombre primero: no se puede escribir sobre uno abierto.
        COMMAND ${DART} compile exe bin/apolo_backend.dart -o ${backend}.new
        COMMAND ${CMAKE_COMMAND} -E rename ${backend}.new ${backend}
        DEPENDS ${backend_sources} backend/pubspec.yaml backend/pubspec.lock
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/backend
        COMMENT "Compilando el servicio de YouTube" VERBATIM)
    add_custom_target(youtube-backend ALL DEPENDS ${backend})
    install(PROGRAMS ${backend} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/apolo-cutefish)
else()
    message(WARNING "No se encontró el SDK de Dart: se compila sin YouTube")
endif()

install(TARGETS reproductor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY iconos-svg/ DESTINATION ${CMAKE_INSTALL_DATADIR}/reproductor/logos)
install(FILES iconos-svg/app/apolo-cutefish.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
# Con la ruta completa: el lanzador no siempre tiene ~/.local/bin en el PATH.
configure_file(data/apolo-cutefish.desktop.in apolo-cutefish.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/apolo-cutefish.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    add_executable(reproductor-uitest tests/uitest.cpp tests/samplelibrary.cpp tests/simulatedengine.cpp)
    target_link_libraries(reproductor-uitest PRIVATE reproductor-ui)
    add_test(NAME ui COMMAND reproductor-uitest ${CMAKE_CURRENT_BINARY_DIR}/capturas)

    add_executable(reproductor-coretest tests/coretest.cpp)
    target_link_libraries(reproductor-coretest PRIVATE reproductor-core PkgConfig::TAGLIB SQLite::SQLite3)
    add_test(NAME biblioteca COMMAND reproductor-coretest biblioteca)
    add_test(NAME guardadas COMMAND reproductor-coretest guardadas)
    add_test(NAME abrir COMMAND reproductor-coretest abrir)
    add_test(NAME letra COMMAND reproductor-coretest letra)
    add_test(NAME sonido COMMAND reproductor-coretest sonido)
    add_test(NAME youtube COMMAND reproductor-coretest youtube)
endif()
