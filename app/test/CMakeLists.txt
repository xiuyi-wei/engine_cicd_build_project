cmake_minimum_required(VERSION 3.16)

# 可执行程序
add_executable(tests
    ${CMAKE_CURRENT_LIST_DIR}/main.cpp
)

# 链接根目录生成的静态库 engine
target_link_libraries(tests PRIVATE engine)

# 设置输出路径在当前目录 build/app/test 下
set_target_properties(tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
