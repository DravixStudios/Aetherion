#pragma once
#include <Shared.Common.h>
#if !CURRENT_ARCH(ARCH_X64)
#error Mat4_SSE is x64 Specific header
#else
#include <immintrin.h>

namespace GPUMath {
	struct alignas(16) Mat4 {
		__m128 rows[4];

		Mat4() = default;

		Mat4(
			float m00, float m01, float m02, float m03,
			float m10, float m11, float m12, float m13,
			float m20, float m21, float m22, float m23,
			float m30, float m31, float m32, float m33
		) {
			rows[0] = _mm_setr_ps(m00, m01, m02, m03);
			rows[1] = _mm_setr_ps(m10, m11, m12, m13);
			rows[2] = _mm_setr_ps(m20, m21, m22, m23);
			rows[3] = _mm_setr_ps(m30, m31, m32, m33);
		}

		static Mat4
		Identity() {
			Mat4 r;

			r.rows[0] = _mm_setr_ps(1, 0, 0, 0);
			r.rows[1] = _mm_setr_ps(0, 1, 0, 0);
			r.rows[2] = _mm_setr_ps(0, 0, 1, 0);
			r.rows[3] = _mm_setr_ps(0, 0, 0, 1);

			return r;
		}

		Mat4
		operator+(const Mat4& other) const {
			Mat4 r;

			for (int i = 0; i < 4; ++i) {
				r.rows[i] = _mm_add_ps(rows[i], other.rows[i]);
			}

			return r;
		}

		Mat4
		operator-(const Mat4& other) const {
			Mat4 r;

			for (int i = 0; i < 4; ++i) {
				r.rows[i] = _mm_sub_ps(rows[i], other.rows[i]);
			}

			return r;
		}

		Mat4
		operator*(float s) const {
			Mat4 r;

			const __m128 scalar = _mm_set1_ps(s);
			for (int i = 0; i < 4; ++i) {
				r.rows[i] = _mm_mul_ps(rows[i], scalar);
			}

			return r;
		}

		Mat4
		operator*(const Mat4& other) const {
			Mat4 r;

			__m128 b0 = _mm_setr_ps(
				Extract(other.rows[0], 0),
				Extract(other.rows[1], 0),
				Extract(other.rows[2], 0),
				Extract(other.rows[3], 0)
			);

			__m128 b1 = _mm_setr_ps(
				Extract(other.rows[0], 1),
				Extract(other.rows[1], 1),
				Extract(other.rows[2], 1),
				Extract(other.rows[3], 1)
			);

			__m128 b2 = _mm_setr_ps(
				Extract(other.rows[0], 2),
				Extract(other.rows[1], 2),
				Extract(other.rows[2], 2),
				Extract(other.rows[3], 2)
			);

			__m128 b3 = _mm_setr_ps(
				Extract(other.rows[0], 3),
				Extract(other.rows[1], 3),
				Extract(other.rows[2], 3),
				Extract(other.rows[3], 3)
			);

			for (int i = 0; i < 4; ++i) {
				__m128 x = _mm_shuffle_ps(rows[i], rows[i], _MM_SHUFFLE(0, 0, 0, 0));
				__m128 y = _mm_shuffle_ps(rows[i], rows[i], _MM_SHUFFLE(1, 1, 1, 1));
				__m128 z = _mm_shuffle_ps(rows[i], rows[i], _MM_SHUFFLE(2, 2, 2, 2));
				__m128 w = _mm_shuffle_ps(rows[i], rows[i], _MM_SHUFFLE(3, 3, 3, 3));

				r.rows[i] = _mm_add_ps(
					_mm_add_ps(_mm_mul_ps(x, b0), _mm_mul_ps(y, b1)),
					_mm_add_ps(_mm_mul_ps(z, b2), _mm_mul_ps(w, b3))
				);
			}

			return r;
		}

		Mat4&
		operator+=(const Mat4& other) {
			for (int i = 0; i < 4; ++i) {
				rows[i] = _mm_add_ps(rows[i], other.rows[i]);
			}

			return *this;
		}

		Mat4&
		operator-=(const Mat4& other) {
			for (int i = 0; i < 4; ++i) {
				rows[i] = _mm_sub_ps(rows[i], other.rows[i]);
			}

			return *this;
		}

		Mat4&
		operator*=(float s) {
			const __m128 scalar = _mm_set1_ps(s);
			for (int i = 0; i < 4; ++i) {
				rows[i] = _mm_mul_ps(rows[i], scalar);
			}

			return *this;
		}

		void
		Store(float* pOut) const {
			for (int i = 0; i < 4; ++i) {
				_mm_storeu_ps(pOut + i * 4, rows[i]);
			}
		}

		struct ConstRowProxy {
			__m128 row;
			float operator[](int col) const {
				ASSERT(col >= 0 && col < 4);
				alignas(16) float tmp[4];
				_mm_store_ps(tmp, row);
				return tmp[col];
			}
		};

		struct RowProxy {
			__m128& row;

			float operator[](int col) const {
				ASSERT(col >= 0 && col < 4);
				alignas(16) float tmp[4];
				_mm_store_ps(tmp, row);
				return tmp[col];
			}

			void Set(int col, float value) {
				ASSERT(col >= 0 && col < 4);
				alignas(16) float tmp[4];
				_mm_store_ps(tmp, row);
				tmp[col] = value;
				row = _mm_load_ps(tmp);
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

	private:
		static float
		Extract(__m128 v, int i) {
			alignas(16) float tmp[4];
			_mm_store_ps(tmp, v);
			return tmp[i];
		}
	};
#endif
} // namespace GPUMath