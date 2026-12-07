#pragma once
#include "Mat4/Mat4.h"

namespace GPUMath {
	static constexpr float PI = 3.1415926535f;

	const float ToRadians(float deg) { return deg * (PI / 180.f); }
} // namespace GPUMath