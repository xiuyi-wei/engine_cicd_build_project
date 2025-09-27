#pragma once
#include "b.h"               // 嵌套 include

#define VERSION 3            // 用于条件编译
#define ENABLE_FEATURE       // 用于 #ifdef

// 常用宏：会在预处理产物中展开
#define ADD(a, b) ((a) + (b))

// 使用 #line 伪造行号/文件名（便于调试信息演示）
#line 2 "hello.c"
