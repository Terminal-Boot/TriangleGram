#pragma once

#include "base/basic_types.h"

namespace Images::StackBlur {

constexpr auto kLanes = 4;


}


#if defined(__aarch64__) || defined(_M_ARM64)
#include "ui/image/image_blur_simd_neon.h"
#elif defined(__SSE2__) \
	|| defined(_M_X64) \
	|| (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include "ui/image/image_blur_simd_sse2.h"
#else
#include "ui/image/image_blur_simd_generic.h"
#endif

namespace Images::StackBlur {

struct QuadStorage {
	alignas(Quad) uchar bytes[sizeof(Quad)];
};

}
