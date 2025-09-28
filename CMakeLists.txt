cmake_minimum_required(VERSION 3.16)
project(EngineCICD LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(include)    # 提供 nlohmann_json_vendored
add_subdirectory(code)       # 生成静态库 engine
add_subdirectory(app/test)   # 生成可执行 tests（链接 engine）
