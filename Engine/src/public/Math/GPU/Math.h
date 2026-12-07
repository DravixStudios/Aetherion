#pragma once
#include "Mat4/Mat4.h"

namespace GPUMath {
	static constexpr float PI = 3.1415926535f;

	inline const float ToRadians(float deg) { return deg * (PI / 180.f); }
	inline Vector3 ToRadians(const Vector3& deg) {
		return Vector3(
			ToRadians(deg.x),
			ToRadians(deg.y),
			ToRadians(deg.z)
		);
	}
} // namespace GPUMath