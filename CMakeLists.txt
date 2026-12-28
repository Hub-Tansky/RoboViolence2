cmake_minimum_required(VERSION 3.25)

# Options come first: they select the vcpkg manifest features, which are read when project() runs the toolchain.
option(BV2_BUILD_CLIENT "Build the bv2 client" ON)
option(BV2_BUILD_SERVER "Build the bv2dedicated server" ON)
option(BV2_BUILD_TESTS "Build the tests (ctest)" ON)
option(BV2_BUILD_MASTER "Build the bv2master master server" ON)
# ADR 0002: OFF builds game/src/CCurlStub.cpp (every request ends at once with no data); ON links libcurl.
option(BV2_WITH_HTTP "Link libcurl for account and report requests" OFF)
if(NOT BV2_BUILD_CLIENT)
  set(VCPKG_MANIFEST_NO_DEFAULT_FEATURES ON)
endif()
if(BV2_WITH_HTTP)
  list(APPEND VCPKG_MANIFEST_FEATURES http)
endif()

project(BaboViolent2 LANGUAGES C CXX)

# Static C++ runtime, as the x64-windows-static vcpkg ports use: players have no (debug) runtime DLLs (ADR 0012)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Release builds carry debug info, split off into symbol files before packaging (ROBO-188, ADR 0051):
# MSVC links a .pdb next to each binary (/Z7 objects: no shared compile .pdb under parallel Ninja); GCC and Clang
# keep DWARF, which packaging/split-symbols.py moves out.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>$<$<CONFIG:Release>:Embedded>")
if(MSVC)
  add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
else()
  add_compile_options($<$<CONFIG:Release>:-g>)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_link_options(-Wl,--build-id) # the key a crash's binary and its .debug file share
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(BV2_SANITIZE "Build with AddressSanitizer and UBSan" OFF)

# Release shown on the main menu (ADR 0046): CI passes the v* tag in the environment; any other build shows 0.0.0-dev.
# The environment seeds the cache on the first configure only; later use -DBV2_VERSION=... or -UBV2_VERSION.
set(BV2_VERSION "$ENV{BV2_VERSION}" CACHE STRING "Release shown on the main menu: a v* tag or a version")
if(BV2_VERSION STREQUAL "")
  set(BV2_VERSION 0.0.0-dev)
endif()
string(REGEX REPLACE "^v" "" ROBOVIOLENCE2_VERSION_TEXT "${BV2_VERSION}")

find_package(Threads REQUIRED)
# GL entry points come from glad; GLU (headers and library) is still the system's (see ARCHITECTURE.md).
find_package(OpenGL REQUIRED COMPONENTS OpenGL OPTIONAL_COMPONENTS GLU)
find_package(SQLite3 REQUIRED)
include(cmake/RV2Sodium.cmake)  # credential HMAC and nonces (ADR 0014)
# CMake 4.x renames the imported target; keep one name for both.
if(TARGET SQLite3::SQLite3)
  set(BV2_SQLITE_TARGET SQLite3::SQLite3)
else()
  set(BV2_SQLITE_TARGET SQLite::SQLite3)
endif()
if(BV2_WITH_HTTP)
  find_package(CURL REQUIRED)
endif()

set(BV2_PLATFORM_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/engine/zeven/include/platform.h")

# Flags shared by every target: platform.h force-included, Windows 10 20H1 API level (ADR 0012), sanitizers.
function(bv2_target_defaults target)
  if(MSVC)
    target_compile_options(${target} PRIVATE "/FI${BV2_PLATFORM_HEADER}" /utf-8 /W4
      # Legacy code classes not worth fixing: narrowing, shadowing, unreferenced parameters, deprecated CRT.
      /wd4100 /wd4244 /wd4267 /wd4456 /wd4457 /wd4458 /wd4459 /wd4996 /wd4201 /wd4505 /wd4702 /wd4706)
    target_compile_definitions(${target} PRIVATE
      _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE NOMINMAX
      _HAS_STD_BYTE=0) # `using namespace std;` and windows.h both define `byte` otherwise
    if(BV2_SANITIZE)
      target_compile_options(${target} PRIVATE /fsanitize=address)
    endif()
  else()
    target_compile_options(${target} PRIVATE -include "${BV2_PLATFORM_HEADER}" -Wall -Wextra
      # Legacy API: string literals passed as char*, sprintf. Not worth rewriting (step 5.3).
      -Wno-deprecated-declarations -Wno-write-strings -Wno-writable-strings
      -Wno-unknown-warning-option)
    if(BV2_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
  endif()
  if(APPLE)
    target_compile_definitions(${target} PRIVATE GL_SILENCE_DEPRECATION)
  endif()
  if(WIN32)
    # NTDDI_WIN10_VB: the API surface of Windows 10 2004-22H2; Windows 11 APIs the SDK guards by NTDDI_VERSION fail to compile (ADR 0012)
    target_compile_definitions(${target} PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=0x0A000008)
  endif()
endfunction()

# Warnings are errors on targets that are clean. Add a target here once it builds without warnings.
function(bv2_target_strict target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /WX)
  else()
    target_compile_options(${target} PRIVATE -Werror)
  endif()
endfunction()

# Game and master code from 2012: cosmetic warning classes stay off (unused names, signed compares, initialiser order),
# everything else is an error. Real defects in these classes are fixed when found.
function(bv2_target_legacy_strict target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /wd4189 /wd4101 /wd4127 /wd4389 /wd4018 /wd4701 /wd4703 /wd4310 /wd4146)
  else()
    target_compile_options(${target} PRIVATE -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable
      -Wno-unused-private-field -Wno-unused-local-typedef -Wno-sign-compare -Wno-reorder -Wno-reorder-ctor
      -Wno-comment -Wno-dangling-else -Wno-type-limits -Wno-implicit-fallthrough
      -Wno-misleading-indentation -Wno-unused-local-typedefs -Wno-format-overflow -Wno-class-memaccess -Wno-unknown-warning-option)
  endif()
  bv2_target_strict(${target})
endfunction()

# Runtime layout: <build>/runtime/{bin, main -> content, master.db, web.db}
set(BV2_RUNTIME_DIR "${CMAKE_BINARY_DIR}/runtime")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${BV2_RUNTIME_DIR}")
foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} "${BV2_RUNTIME_DIR}")
endforeach()
# <runtime>/main is the game's data root: content/ entries are linked in, bv2.example.cfg is copied from config/, and placeholder assets are generated next to them (nothing is ever written into content/).
set(BV2_DATA_DIR "${BV2_RUNTIME_DIR}/main")
file(MAKE_DIRECTORY "${BV2_DATA_DIR}")
function(bv2_link_dir src dst)
  if(EXISTS "${dst}")
    return()
  endif()
  file(CREATE_LINK "${src}" "${dst}" SYMBOLIC RESULT result)
  if(NOT result STREQUAL "0" AND WIN32)
    file(TO_NATIVE_PATH "${dst}" dst_native)
    file(TO_NATIVE_PATH "${src}" src_native)
    execute_process(COMMAND cmd /c mklink /J "${dst_native}" "${src_native}" OUTPUT_QUIET RESULT_VARIABLE result)
  endif()
  if(NOT result STREQUAL "0")
    message(WARNING "Could not link ${dst} to ${src}; copy it by hand.")
  endif()
endfunction()
set(BV2_CONTENT_LINKS bots languages LaunchScript sprays)  # content/ entries runtime/main links to (the install copies them)
foreach(entry ${BV2_CONTENT_LINKS})
  bv2_link_dir("${CMAKE_SOURCE_DIR}/content/${entry}" "${BV2_DATA_DIR}/${entry}")
endforeach()
# The game's own maps (content/maps, owner-made, GPL like the code) go into main/maps, the only maps it ships; the game
# also finds them in the package's main/maps when BV2_DATA_DIR is the data root (Paths.h).
file(GLOB bv2_own_maps CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/content/maps/*.bvm")
foreach(map ${bv2_own_maps})
  get_filename_component(map_file "${map}" NAME)
  configure_file("${map}" "${BV2_DATA_DIR}/maps/${map_file}" COPYONLY)
endforeach()
# The base pack's few real files: images (content/textures, GPL, e.g. the first-run splash, ROBO-275) and the font with its
# licence (content/fonts, OFL, ROBO-391). tools/gen-placeholder-content.py skips their pack.tsv rows.
file(GLOB bv2_own_files RELATIVE "${CMAKE_SOURCE_DIR}/content" CONFIGURE_DEPENDS
  "${CMAKE_SOURCE_DIR}/content/textures/*.png" "${CMAKE_SOURCE_DIR}/content/fonts/*.ttf" "${CMAKE_SOURCE_DIR}/content/fonts/*.txt")
foreach(own_file ${bv2_own_files})
  configure_file("${CMAKE_SOURCE_DIR}/content/${own_file}" "${BV2_DATA_DIR}/${own_file}" COPYONLY)
endforeach()
# Defaults only: the game keeps the user's settings in its pref directory (ADR 0007).
configure_file("${CMAKE_SOURCE_DIR}/config/bv2.example.cfg" "${BV2_DATA_DIR}/bv2.example.cfg" COPYONLY)

option(BV2_PLACEHOLDER_CONTENT "Generate placeholder textures, sounds and models (the originals are not in the repo)" ON)
if(BV2_PLACEHOLDER_CONTENT)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_custom_command(
    OUTPUT "${BV2_DATA_DIR}/pack.tsv"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/gen-placeholder-content.py" "${BV2_DATA_DIR}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/gen-placeholder-content.py" "${CMAKE_SOURCE_DIR}/content/base-pack.tsv"
    COMMENT "Generating placeholder game data")
  add_custom_target(bv2_placeholder_content DEPENDS "${BV2_DATA_DIR}/pack.tsv")
endif()

# Game assets fetched at configure time (ROBO-261, ADR ROBO-261) into runtime/packs/<kind>, which the game stacks over the
# placeholders when it runs from the build tree (not with --placeholders). Never installed or packaged.
#   -DRV2_ASSETS=robo_art   the pinned Robo Violence 2 art pack (default; CI builds default to none)
#   -DRV2_ASSETS=url        any pack at -DRV2_ASSETS_URL=<https URL of a .tar.gz or .zip> holding main/pack.tsv; no pin
#   url needs Python 3 (tools/safe-extract.py unpacks archives that have no hash pin)
#   -DRV2_ASSETS=none       no network access (distro and CI builds)
# Kinds combine as a list, e.g. "robo_art;url"; the game stacks them placeholders < robo_art < url.
# A failed or offline download warns and keeps the placeholders. Downloads are cached in RV2_ASSETS_CACHE.
if(DEFINED ENV{CI})
  set(rv2_assets_default none)
else()
  set(rv2_assets_default robo_art)
endif()
set(RV2_ASSETS "${rv2_assets_default}" CACHE STRING "Game assets to fetch: robo_art, url, none, or a list")
set_property(CACHE RV2_ASSETS PROPERTY STRINGS robo_art url none "robo_art;url")
set(RV2_ASSETS_URL "" CACHE STRING "https URL of a pack archive (.tar.gz or .zip) for RV2_ASSETS=url")
include(cmake/RV2Assets.cmake)
rv2_default_assets_cache(rv2_assets_cache_default)
set(RV2_ASSETS_CACHE "${rv2_assets_cache_default}" CACHE PATH "Download cache for RV2_ASSETS, outside the build tree")
if("url" IN_LIST RV2_ASSETS AND RV2_ASSETS_URL AND NOT RV2_ASSETS_URL MATCHES "^https://")
  message(WARNING "RV2_ASSETS: RV2_ASSETS_URL must be an https:// URL; url skipped")
  set(RV2_ASSETS_URL "") # file:// is for tests/assets_fetch.cmake only
endif()
set(rv2_assets_python "")
if("url" IN_LIST RV2_ASSETS) # check-pack.py, safe-extract.py
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    set(rv2_assets_python "${Python3_EXECUTABLE}")
  endif()
endif()
# a pin bump re-runs the configure step, so the build fetches the new version
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/game/src/ArtPack.cpp")
rv2_fetch_assets(KINDS ${RV2_ASSETS} OUT "${BV2_RUNTIME_DIR}/packs" CACHE "${RV2_ASSETS_CACHE}"
                 SOURCE "${CMAKE_SOURCE_DIR}" URL "${RV2_ASSETS_URL}" PYTHON "${rv2_assets_python}")

add_subdirectory(engine/zeven)
add_subdirectory(engine/babonet)
add_subdirectory(engine/dko)
add_subdirectory(engine/credentials)
add_subdirectory(tools)
if(BV2_BUILD_CLIENT OR BV2_BUILD_SERVER)
  add_subdirectory(game)
endif()
if(BV2_BUILD_MASTER)
  add_subdirectory(masterserver)
endif()
if(BV2_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# Install layout (FHS; the game looks for <prefix>/share/bv2/main next to <prefix>/bin): the binaries and the data root
# as the build's runtime/main holds it (content/ entries, bv2.example.cfg, generated placeholders). On macOS the bundle
# holds the content in Contents/Resources instead. The Linux .deb is this install (packaging/make_deb.py, ADR 0031):
# the default component and icons, without the master (component master).
include(GNUInstallDirs)
foreach(tgt bv2 bv2dedicated)
  if(TARGET ${tgt})
    install(TARGETS ${tgt} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
  endif()
endforeach()
if(TARGET bv2master)
  install(TARGETS bv2master RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT master)
endif()
# install(DIRECTORY) would copy runtime/main's links to content/ as links: those entries come from content/ itself
string(REGEX REPLACE "([][+.*()^$?|\\])" "\\\\\\1" bv2_data_dir_regex "${BV2_DATA_DIR}")  # a path with "(x86)" or "+"
set(bv2_link_excludes "")
foreach(entry ${BV2_CONTENT_LINKS})
  list(APPEND bv2_link_excludes REGEX "^${bv2_data_dir_regex}/${entry}$" EXCLUDE)
endforeach()
install(DIRECTORY "${BV2_DATA_DIR}/" DESTINATION ${CMAKE_INSTALL_DATADIR}/bv2/main ${bv2_link_excludes})
list(TRANSFORM BV2_CONTENT_LINKS PREPEND "${CMAKE_SOURCE_DIR}/content/" OUTPUT_VARIABLE bv2_link_sources)
install(DIRECTORY ${bv2_link_sources} DESTINATION ${CMAKE_INSTALL_DATADIR}/bv2/main)
# A package that holds the art pack instead of downloading it (Flatpak; ADR ROBO-380): it goes beside main/, where the
# game stacks it (bv2::buildPacksDir), with the licence texts the art licence asks for.
set(RV2_INSTALL_ART_PACK "" CACHE FILEPATH "Local rv2-art-<version>.tar.gz of the pinned version to install with the game")
if(RV2_INSTALL_ART_PACK)
  rv2_read_define("${CMAKE_SOURCE_DIR}/game/src/ArtPack.cpp" RV2_ART_PACK_SHA256 rv2_art_sha256)
  rv2_read_define("${CMAKE_SOURCE_DIR}/game/src/ArtPack.cpp" RV2_ART_PACK_VERSION rv2_art_version)
  rv2_prepare_art_install("${RV2_INSTALL_ART_PACK}" "${CMAKE_BINARY_DIR}/install-art" "${rv2_art_sha256}" "${rv2_art_version}")
  install(DIRECTORY "${CMAKE_BINARY_DIR}/install-art/" DESTINATION ${CMAKE_INSTALL_DATADIR}/bv2/packs/robo_art)
  install(FILES LICENSE.txt NOTICE.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/roboviolence2)
  # glad's notice, as packaging/make-package.py writes it; the packager adds those of the libraries it builds
  file(READ engine/zeven/third_party/glad/include/KHR/khrplatform.h rv2_khr)
  string(FIND "${rv2_khr}" "/*" rv2_from)
  string(FIND "${rv2_khr}" "*/" rv2_to)
  math(EXPR rv2_length "${rv2_to} + 2 - ${rv2_from}")
  string(SUBSTRING "${rv2_khr}" ${rv2_from} ${rv2_length} rv2_khr)
  file(WRITE "${CMAKE_BINARY_DIR}/glad.txt" "glad 2.0.8 generated loader: WTFPL OR CC0-1.0.\n\nKHR/khrplatform.h:\n${rv2_khr}\n")
  install(FILES packaging/legal/LICENSE-ART.txt packaging/legal/TRADEMARKS.md "${CMAKE_BINARY_DIR}/glad.txt"
          DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/roboviolence2/licenses)
endif()
# ROBO-261: an install (and so the .deb) fails when a file it wrote matches an original BV2 asset; the original data is
# not redistributable, and RV2_ASSETS packs in runtime/packs are never installed. packaging/make-package.py checks its
# stage the same way for the other packages.
install(CODE "
  include(\"${CMAKE_SOURCE_DIR}/cmake/RV2Assets.cmake\")
  rv2_original_hashes(\"${CMAKE_SOURCE_DIR}\" rv2_hashes)
  set(rv2_installed \${CMAKE_INSTALL_MANIFEST_FILES})
  if(DEFINED ENV{DESTDIR}) # the manifest lists paths without DESTDIR (the .deb installs with one)
    list(TRANSFORM rv2_installed PREPEND \"\$ENV{DESTDIR}\")
  endif()
  foreach(rv2_f IN LISTS rv2_installed)
    if(NOT EXISTS \"\${rv2_f}\" AND NOT IS_SYMLINK \"\${rv2_f}\")
      message(FATAL_ERROR \"ROBO-261 original-file check: \${rv2_f} is in the install manifest but not on disk\")
    endif()
  endforeach()
  rv2_original_files_in(\"\${rv2_installed}\" \"\${rv2_hashes}\" rv2_found)
  if(rv2_found)
    message(FATAL_ERROR \"Original BV2 files in the install, which may not be redistributed (ROBO-261): \${rv2_found}\")
  endif()
  message(STATUS \"No original BV2 files in the install (ROBO-261)\")")
if(UNIX AND NOT APPLE)
  install(FILES packaging/linux/com.roboviolence.RoboViolence2.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES packaging/linux/com.roboviolence.RoboViolence2.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
  install(DIRECTORY packaging/icons/hicolor DESTINATION ${CMAKE_INSTALL_DATADIR}/icons COMPONENT icons)
endif()
