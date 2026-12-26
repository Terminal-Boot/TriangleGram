#pragma once

#include <Unknwn.h>

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) < (b) ? (b) : (a))

#include <gdiplus.h>

#undef min
#undef max
