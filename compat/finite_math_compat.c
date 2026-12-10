/*
 * glibc 2.31 起移除了 __powf_finite / __expf_finite 等旧符号，
 * 而 cocos2d-x 3.17 自带的 2019 年版 chipmunk 预编译库仍引用它们。
 * 这里提供等价转发实现，保证在 Ubuntu 24.04 上可以链接。
 */
#include <math.h>

float __powf_finite(float x, float y) { return powf(x, y); }
float __expf_finite(float x) { return expf(x); }
