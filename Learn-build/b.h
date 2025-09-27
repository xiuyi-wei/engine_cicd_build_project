#pragma once

/* 这是块注释：会在预处理产物里被删除 */
#define B 42

#ifdef ENABLE_EXPERIMENT
#  define EXP 1
#else
#  define EXP 0
#endif
