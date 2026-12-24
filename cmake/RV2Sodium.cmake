# The target unofficial-sodium::sodium: from vcpkg's package when there is one, else from a system libsodium (Linux
# distributions, Flatpak), which ships no CMake package (ROBO-379).
find_package(unofficial-sodium CONFIG QUIET)
if(NOT TARGET unofficial-sodium::sodium)
  find_path(BV2_SODIUM_INCLUDE_DIR sodium.h)
  find_library(BV2_SODIUM_LIBRARY sodium)
  if(NOT BV2_SODIUM_INCLUDE_DIR OR NOT BV2_SODIUM_LIBRARY)
    message(FATAL_ERROR "libsodium not found (vcpkg port libsodium, or apt install libsodium-dev)")
  endif()
  message(STATUS "libsodium: system library ${BV2_SODIUM_LIBRARY}")
  add_library(unofficial-sodium::sodium UNKNOWN IMPORTED)
  set_target_properties(unofficial-sodium::sodium PROPERTIES
    IMPORTED_LOCATION "${BV2_SODIUM_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${BV2_SODIUM_INCLUDE_DIR}")
endif()
