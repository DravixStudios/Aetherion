#pragma once
#include <Shared.Common.h>

#if !CURRENT_ARCH(ARCH_ARM)
#error Mat4_Neon is ARM Specific header
#else

#include <arm_neon.h>

namespace GPUMath {
	struct alignas(16) Mat4 {
		float32x4_t rows[4];

		Mat4() = default;

		Mat4(
			float m00, float m01, float m02, float m03,
			float m10, float m11, float m12, float m13,
			float m20, float m21, float m22, float m23,
			float m30, float m31, float m32, float m33
		) {
			const float r0[4] = { m00, m01, m02, m03 };
			const float r1[4] = { m10, m11, m12, m13 };
			const float r2[4] = { m20, m21, m22, m23 };
			const float r3[4] = { m30, m31, m32, m33 };

			rows[0] = vld1q_f32(r0);
			rows[1] = vld1q_f32(r1);
			rows[2] = vld1q_f32(r2);
			rows[3] = vld1q_f32(r3);
		}

		static Mat4
		Identity() {
			Mat4 r;

			r.rows[0] = vdupq_n_f32(0.f);
			r.rows[1] = vdupq_n_f32(0.f);
			r.rows[2] = vdupq_n_f32(0.f);
			r.rows[3] = vdupq_n_f32(0.f);

			r.rows[0] = vsetq_lane_f32(1.f, r.rows[0], 0);
			r.rows[1] = vsetq_lane_f32(1.f, r.rows[1], 1);
			r.rows[2] = vsetq_lane_f32(1.f, r.rows[2], 2);
			r.rows[3] = vsetq_lane_f32(1.f, r.rows[3], 3);

			return r;
		}

		Mat4
		operator+(const Mat4& other) const {
			Mat4 r;

			for (int i = 0; i < 4; ++i) {
				r.rows[i] = vaddq_f32(rows[i], other.rows[i]);
			}

			return r;
		}

		Mat4
		operator-(const Mat4& other) const {
			Mat4 r;

			for (int i = 0; i < 4; ++i) {
				r.rows[i] = vsubq_f32(rows[i], other.rows[i]);
			}

			return r;
		}

		Mat4
		operator*(float s) const {
			Mat4 r;

			const float32x4_t scalar = vdupq_n_f32(s);

			for (int i = 0; i < 4; ++i) {
				r.rows[i] = vmulq_f32(rows[i], scalar);
			}

			return r;
		}

		Mat4
		operator*(const Mat4& other) const {
			Mat4 r;

			// Extract columns from other
			float32x4_t b0 = vdupq_n_f32(vgetq_lane_f32(other.rows[0], 0));
			b0 = vsetq_lane_f32(vgetq_lane_f32(other.rows[1], 0), b0, 1);
			b0 = vsetq_lane_f32(vgetq_lane_f32(other.rows[2], 0), b0, 2);
			b0 = vsetq_lane_f32(vgetq_lane_f32(other.rows[3], 0), b0, 3);

			float32x4_t b1 = vdupq_n_f32(vgetq_lane_f32(other.rows[0], 1));
			b1 = vsetq_lane_f32(vgetq_lane_f32(other.rows[1], 1), b1, 1);
			b1 = vsetq_lane_f32(vgetq_lane_f32(other.rows[2], 1), b1, 2);
			b1 = vsetq_lane_f32(vgetq_lane_f32(other.rows[3], 1), b1, 3);

			float32x4_t b2 = vdupq_n_f32(vgetq_lane_f32(other.rows[0], 2));
			b2 = vsetq_lane_f32(vgetq_lane_f32(other.rows[1], 2), b2, 1);
			b2 = vsetq_lane_f32(vgetq_lane_f32(other.rows[2], 2), b2, 2);
			b2 = vsetq_lane_f32(vgetq_lane_f32(other.rows[3], 2), b2, 3);

			float32x4_t b3 = vdupq_n_f32(vgetq_lane_f32(other.rows[0], 3));
			b3 = vsetq_lane_f32(vgetq_lane_f32(other.rows[1], 3), b3, 1);
			b3 = vsetq_lane_f32(vgetq_lane_f32(other.rows[2], 3), b3, 2);
			b3 = vsetq_lane_f32(vgetq_lane_f32(other.rows[3], 3), b3, 3);

			for (int i = 0; i < 4; ++i) {
				const float32x4_t x = vdupq_n_f32(vgetq_lane_f32(rows[i], 0));
				const float32x4_t y = vdupq_n_f32(vgetq_lane_f32(rows[i], 1));
				const float32x4_t z = vdupq_n_f32(vgetq_lane_f32(rows[i], 2));
				const float32x4_t w = vdupq_n_f32(vgetq_lane_f32(rows[i], 3));

				float32x4_t result = vmulq_f32(x, b0);

				result = vmlaq_f32(result, y, b1);
				result = vmlaq_f32(result, z, b2);
				result = vmlaq_f32(result, w, b3);

				r.rows[i] = result;
			}

			return r;
		}

		Mat4&
		operator+=(const Mat4& other) {
			for (int i = 0; i < 4; ++i) {
				rows[i] = vaddq_f32(rows[i], other.rows[i]);
			}

			return *this;
		}

		Mat4&
		operator-=(const Mat4& other) {
			for (int i = 0; i < 4; ++i) {
				rows[i] = vsubq_f32(rows[i], other.rows[i]);
			}

			return *this;
		}

		Mat4&
		operator*=(float s) {
			const float32x4_t scalar = vdupq_n_f32(s);

			for (int i = 0; i < 4; ++i) {
				rows[i] = vmulq_f32(rows[i], scalar);
			}

			return *this;
		}

		void
		Store(float* pOut) const {
			for (int i = 0; i < 4; ++i) {
				vst1q_f32(pOut + i * 4, rows[i]);
			}
		}

		struct ConstRowProxy {
			float32x4_t row;

			float operator[](int col) const {
				ASSERT(col >= 0 && col < 4);
				alignas(16) float tmp[4];
				vst1q_f32(tmp, row);
				return tmp[col];
			}
		};

		struct RowProxy {
			float32x4_t& row;

			float operator[](int col) const {
				ASSERT(col >= 0 && col < 4);
				alignas(16) float tmp[4];
				vst1q_f32(tmp, row);
				return tmp[col];
			}

			void Set(int col, float value) {
				ASSERT(col >= 0 && col < 4);
				alignas(16) float tmp[4];
				vst1q_f32(tmp, row);
				tmp[col] = value;
				row = vld1q_f32(tmp);
			}
		};

		ConstRowProxy 
		operator[](int row) const {
			ASSERT(row >= 0 && row < 4);
			return ConstRowProxy{ rows[row] };
		}

		RowProxy 
		operator[](int row) {
			ASSERT(row >= 0 && row < 4);
			return RowProxy{ rows[row] };
		}
	};
} // namespace GPUMath
#endif