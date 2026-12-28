# render: the only module that hands geometry to the graphics system (ADR ROBO-018).
add_library(render STATIC src/draw.cpp)
target_include_directories(render PUBLIC include)
target_link_libraries(render PRIVATE glad)
bv2_target_defaults(render)
bv2_target_strict(render)
