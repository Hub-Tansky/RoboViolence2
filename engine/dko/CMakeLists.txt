# dko: .DKO model loader and ray/sphere intersection. dko_console, for the server and tools, is the same without drawing.
foreach(target dko dko_console)
  add_library(${target} STATIC
    src/CdkoAnimation.cpp
    src/CdkoMaterial.cpp
    src/CdkoMesh.cpp
    src/CdkoModel.cpp
    src/CFace.cpp
    src/COctree.cpp
    src/dko.cpp
    src/eHierarchic.cpp
    src/ePTexture.cpp
  )
  target_include_directories(${target} PUBLIC include PRIVATE src)
  target_link_libraries(${target} PUBLIC zeven_core)
  bv2_target_defaults(${target})
  bv2_target_strict(${target})
endforeach()
target_compile_definitions(dko_console PUBLIC CONSOLE)
