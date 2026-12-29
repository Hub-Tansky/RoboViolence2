# render: takes geometry and hands it to the graphics system, SDL_GPU (ADR ROBO-018, ROBO-441).
find_package(SDL3 CONFIG REQUIRED)
add_library(render STATIC src/draw.cpp src/gl_state.cpp src/gpu.cpp)
target_include_directories(render PUBLIC include)
target_link_libraries(render PRIVATE SDL3::SDL3)
bv2_target_defaults(render)
bv2_target_strict(render)
