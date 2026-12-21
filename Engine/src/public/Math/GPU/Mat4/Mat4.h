#pragma once
#include <Shared.Common.h>
#include <cmath>

#include <Math/Vector3.h>
#include <Math/Vector4.h>

#if CURRENT_ARCH(ARCH_X64)
#include <Math/GPU/Mat4/Mat4_SSE.h>
#elif CURRENT_ARCH(ARCH_ARM)
#include <Math/GPU/Mat4/Mat4_Neon.h>
#else
#include <Math/GPU/Mat4/Mat4_Scalar.h>
#endif

namespace GPUMath
{
inline Mat4 operator*(float s, const Mat4 &m)
{
  return m * s;
}

inline Mat4 MakeMat4(const float *m)
{
  return Mat4(m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10],
              m[11], m[12], m[13], m[14], m[15]);
}

inline void StoreMat4(const Mat4 &m, float *pOut)
{
  m.Store(pOut);
}

inline Mat4 Transpose(const Mat4 &m)
{
  float a[16];
  float r[16];

  StoreMat4(m, a);

  for (int i = 0; i < 4; ++i)
  {
    for (int j = 0; j < 4; ++j)
    {
      r[i * 4 + j] = a[j * 4 + i];
    }
  }

  return MakeMat4(r);
}

/**
 * Inverse 4x4
 *
 * @returns false if the matrix is singular
 */
inline bool Inverse(const Mat4 &m, Mat4 &out)
{
  float a[4][8] = {};

  float values[16];
  StoreMat4(m, values);

  for (int i = 0; i < 4; ++i)
  {
    for (int j = 0; j < 4; ++j)
    {
      a[i][j] = values[i * 4 + j];
    }
    a[i][i + 4] = 1.f;
  }

  for (int i = 0; i < 4; ++i)
  {
    int pivot = i;

    for (int j = i + 1; j < 4; ++j)
    {
      if (std::fabs(a[j][i]) > std::fabs(a[pivot][i]))
      {
        pivot = j;
      }
    }

    if (std::fabs(a[pivot][i]) < 1e-8f)
    {
      return false;
    }

    if (pivot != i)
    {
      for (int j = 0; j < 8; ++j)
      {
        const float temp = a[i][j];
        a[i][j] = a[pivot][j];
        a[pivot][j] = temp;
      }
    }

    const float divisor = a[i][i];
    for (int j = 0; j < 8; ++j)
    {
      a[i][j] /= divisor;
    }

    for (int j = 0; j < 4; ++j)
    {
      if (j == i)
        continue;

      const float factor = a[j][i];
      for (int k = 0; k < 8; ++k)
      {
        a[j][k] -= factor * a[i][k];
      }
    }
  }

  float result[16];
  for (int i = 0; i < 4; ++i)
  {
    for (int j = 0; j < 4; ++j)
    {
      result[i * 4 + j] = a[i][j + 4];
    }
  }

  out = MakeMat4(result);
  return true;
}

inline Mat4 Inverse(Mat4 &m)
{
  Mat4 r;
  Inverse(m, r);
  return r;
}

inline Mat4 Inverse(const Mat4 &m)
{
  Mat4 r;
  Inverse(m, r);
  return r;
}

/**
 * Affine inverse
 *
 * Assumes last row = [0, 0, 0, 1]
 */
inline bool AffineInverse(const Mat4 &m, Mat4 &out)
{
  float v[16];
  StoreMat4(m, v);

  float a[3][6] = {};

  for (int i = 0; i < 3; ++i)
  {
    for (int j = 0; j < 3; ++j)
    {
      a[i][j] = v[i * 4 + j];
    }

    a[i][i + 3] = 1.f;
  }

  for (int i = 0; i < 3; ++i)
  {
    int pivot = i;

    for (int j = i + 1; j < 3; ++j)
    {
      if (std::fabs(a[j][i]) > std::fabs(a[pivot][i]))
      {
        pivot = j;
      }
    }

    if (std::fabs(a[pivot][i]) < 1e-8f)
    {
      return false;
    }

    if (pivot != i)
    {
      for (int j = 0; j < 6; ++j)
      {
        const float temp = a[i][j];
        a[i][j] = a[pivot][j];
        a[pivot][j] = temp;
      }
    }

    const float divisor = a[i][i];

    for (int j = 0; j < 6; ++j)
    {
      a[i][j] /= divisor;
    }

    for (int j = 0; j < 3; ++j)
    {
      if (j == i)
        continue;

      const float factor = a[j][i];

      for (int k = 0; k < 6; ++k)
      {
        a[j][k] -= factor * a[i][k];
      }
    }
  }

  float r[16] = {};

  for (int i = 0; i < 3; ++i)
  {
    for (int j = 0; j < 3; ++j)
    {
      r[i * 4 + j] = a[i][j + 3];
    }
  }

  // Inverse translation = -R^-1 * T

  for (int i = 0; i < 3; ++i)
  {
    r[i * 4 + 3] =
        -(r[i * 4 + 0] * v[3] + r[i * 4 + 1] * v[7] + r[i * 4 + 2] * v[11]);
  }

  r[15] = 1.f;

  out = MakeMat4(r);
  return true;
}

inline Mat4 AffineInverse(Mat4 &m)
{
  Mat4 r;
  ASSERT(AffineInverse(m, r));
  return r;
}

inline Mat4 AffineInverse(const Mat4 &m)
{
  Mat4 r;
  ASSERT(AffineInverse(m, r));
  return r;
}

/**
 * Left handed perspective FOV
 */
inline Mat4 PerspectiveFovLH(float fovY, float aspect, float nearZ, float farZ)
{
  const float yScale = 1.f / std::tan(fovY * .5f);
  const float xScale = yScale / aspect;

  const float range = farZ / (farZ - nearZ);

  return Mat4(xScale, 0.f, 0.f, 0.f, 0.f, yScale, 0.f, 0.f, 0.f, 0.f, range,
              -nearZ * range, 0.f, 0.f, 1.f, 0.f);
}

/**
 * Right handed perspective FOV
 */
inline Mat4 PerspectiveFovRH(float fovY, float aspect, float nearZ, float farZ)
{
  const float yScale = 1.f / std::tan(fovY * .5f);
  const float xScale = yScale / aspect;

  const float range = farZ / (nearZ - farZ);

  return Mat4(xScale, 0.f, 0.f, 0.f, 0.f, yScale, 0.f, 0.f, 0.f, 0.f, range,
              nearZ * range, 0.f, 0.f, -1.f, 0.f);
}

/**
 * Left handed perspective Width / Height
 */
inline Mat4 PerspectiveLH(float width, float height, float nearZ, float farZ)
{
  const float xScale = 2.f * nearZ / width;
  const float yScale = 2.f * nearZ / height;

  const float range = farZ / (farZ - nearZ);

  return Mat4(xScale, 0.f, 0.f, 0.f, 0.f, yScale, 0.f, 0.f, 0.f, 0.f, range,
              -nearZ * range, 0.f, 0.f, 1.f, 0.f);
}

/**
 * Left handed orthographic
 */
inline Mat4 OrthographicLH(float width, float height, float nearZ, float farZ)
{
  const float range = 1.f / (farZ - nearZ);

  return Mat4(2.f / width, 0.f, 0.f, 0.f, 0.f, 2.f / height, 0.f, 0.f, 0.f, 0.f,
              range, -nearZ * range, 0.f, 0.f, 0.f, 1.f);
}

/**
 * Right handed orthographic
 */
inline Mat4 OrthographicRH(float width, float height, float nearZ, float farZ)
{
  const float range = 1.f / (nearZ - farZ);

  return Mat4(2.f / width, 0.f, 0.f, 0.f, 0.f, 2.f / height, 0.f, 0.f, 0.f, 0.f,
              range, nearZ * range, 0.f, 0.f, 0.f, 1.f);
}

inline Mat4 Scale(float x, float y, float z)
{
  return Mat4(x, 0.f, 0.f, 0.f, 0.f, y, 0.f, 0.f, 0.f, 0.f, z, 0.f, 0.f, 0.f,
              0.f, 1.f);
}

inline Mat4 Scale(float s)
{
  return Scale(s, s, s);
}

inline Mat4 Translation(float x, float y, float z)
{
  return Mat4(1.f, 0.f, 0.f, x, 0.f, 1.f, 0.f, y, 0.f, 0.f, 1.f, z, 0.f, 0.f,
              0.f, 1.f);
}

inline Mat4 RotationX(float angle)
{
  const float c = std::cos(angle);
  const float s = std::sin(angle);

  return Mat4(1.f, 0.f, 0.f, 0.f, 0.f, c, -s, 0.f, 0.f, s, c, 0.f, 0.f, 0.f,
              0.f, 1.f);
}

inline Mat4 RotationY(float angle)
{
  const float c = std::cos(angle);
  const float s = std::sin(angle);

  return Mat4(c, 0.f, s, 0.f, 0.f, 1.f, 0.f, 0.f, -s, 0.f, c, 0.f, 0.f, 0.f,
              0.f, 1.f);
}

inline Mat4 RotationZ(float angle)
{
  const float c = std::cos(angle);
  const float s = std::sin(angle);

  return Mat4(c, -s, 0.f, 0.f, s, c, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f,
              0.f, 1.f);
}

inline Mat4 RotationXYZ(float x, float y, float z)
{
  return RotationZ(z) * RotationY(y) * RotationX(x);
}

inline Mat4 Rotate(const Mat4 &m, Vector3 rot)
{
  return m * RotationXYZ(rot.x, rot.y, rot.z);
}

inline Mat4 Translate(Mat4 &m, Vector3 v)
{
  Mat4 translation = Translation(v.x, v.y, v.z);
  return m * translation;
}

inline Mat4 LookAtLH(const Vector3 &eye, const Vector3 &target,
                     const Vector3 &up)
{
  const Vector3 zAxis = Vector3::Normalize(target - eye);
  const Vector3 xAxis = Vector3::Normalize(Vector3::Cross(up, zAxis));
  const Vector3 yAxis = Vector3::Cross(zAxis, xAxis);

  return Mat4(xAxis.x, xAxis.y, xAxis.z, -Vector3::Dot(xAxis, eye), yAxis.x,
              yAxis.y, yAxis.z, -Vector3::Dot(yAxis, eye), zAxis.x, zAxis.y,
              zAxis.z, -Vector3::Dot(zAxis, eye), 0.f, 0.f, 0.f, 1.f);
}

inline Mat4 LookAtRH(const Vector3 &eye, const Vector3 &target,
                     const Vector3 &up)
{
  const Vector3 zAxis = Vector3::Normalize(eye - target);
  const Vector3 xAxis = Vector3::Normalize(Vector3::Cross(up, zAxis));
  const Vector3 yAxis = Vector3::Cross(zAxis, xAxis);

  return Mat4(xAxis.x, xAxis.y, xAxis.z, -Vector3::Dot(xAxis, eye), yAxis.x,
              yAxis.y, yAxis.z, -Vector3::Dot(yAxis, eye), zAxis.x, zAxis.y,
              zAxis.z, -Vector3::Dot(zAxis, eye), 0.f, 0.f, 0.f, 1.f);
}

inline Mat4 LookAt(const Vector3 &eye, const Vector3 &target, const Vector3 &up)
{
  return LookAtRH(eye, target, up);
}

inline Vector4 Multiply(const Mat4 &m, const Vector4 &v)
{
  float rows[16];
  StoreMat4(m, rows);

  return Vector4(
      rows[0] * v.x + rows[1] * v.y + rows[2] * v.z + rows[3] * v.w,
      rows[4] * v.x + rows[5] * v.y + rows[6] * v.z + rows[7] * v.w,
      rows[8] * v.x + rows[9] * v.y + rows[10] * v.z + rows[11] * v.w,
      rows[12] * v.x + rows[13] * v.y + rows[14] * v.z + rows[15] * v.w);
}

inline Vector4 operator*(const Mat4 &m, const Vector4 &v)
{
  return Multiply(m, v);
}
} // namespace GPUMath