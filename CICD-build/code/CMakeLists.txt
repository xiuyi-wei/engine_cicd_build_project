# code/CMakeLists.txt
file(GLOB_RECURSE ENGINE_SRC CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
add_library(engine STATIC ${ENGINE_SRC})
target_link_libraries(engine PUBLIC nlohmann_json_vendored)
target_include_directories(engine PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)
