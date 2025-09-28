#!/bin/bash

# CMakeLists.txt
rm -rf build
cmake -S . -B build
cmake --build build -j
# 可执行在子目录 build/app/test 下：

cp ./build/code/libengine.a ./bin/
cp ./build/app/test/tests ./app/test/tests

cd app/test
./tests