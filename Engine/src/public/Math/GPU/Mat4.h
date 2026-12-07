#pragma once
#include <Shared.Common.h>

#if CURRENT_ARCH(ARCH_X64)
#include <Math/GPU/Mat4_SSE.h>
#elif CURRENT_ARCH(ARCH_ARM)
#include <Math/GPU/Mat4_Neon.h>
#else
#include <Math/GPU/Mat4_Scalar.h>
#endif

inline Mat4
operator*(float s, const Mat4& m) {
	return m * s;
}