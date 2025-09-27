#include <stdio.h>
#include "config.h"          // 这里面又会包含 b.h

#define SQR(x) ((x) * (x))   // 宏展开示例

#pragma message("compiling main.c with pragmas kept") // #pragma 会被保留

int main(void) {
    // 这是单行注释：预处理后会被删除
    /* 这是块注释：也会被删除 */

#if VERSION >= 3
    const char* ver = "v3+";
#elif VERSION == 2
    const char* ver = "v2";
#else
    const char* ver = "legacy";
#endif

#ifdef ENABLE_FEATURE
    int val = ADD(B, 8);     // 使用宏 + 来自 b.h 的 B
#else
    int val = 0;
#endif

    printf("ver=%s, EXP=%d, val=%d, SQR(3)=%d\n", ver, EXP, val, SQR(3));
    return 0;
}
