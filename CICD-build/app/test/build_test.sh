#!/bin/bash

# CMakeLists.txt
rm -rf build
cmake -S . -B build
cmake --build build -j
