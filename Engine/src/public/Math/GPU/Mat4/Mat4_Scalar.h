#pragma once
#include <Shared.Common.h>

namespace GPUMath
{
struct alignas(16) Mat4
{
  float rows[4][4];

  Mat4() = default;

  Mat4(float m00, float m01, float m02, float m03, float m10, float m11,
       float m12, float m13, float m20, float m21, float m22, float m23,
       float m30, float m31, float m32, float m33)
  {
    rows[0][0] = m00;
    rows[0][1] = m01;
    rows[0][2] = m02;
    rows[0][3] = m03;

    rows[1][0] = m10;
    rows[1][1] = m11;
    rows[1][2] = m12;
    rows[1][3] = m13;

    rows[2][0] = m20;
    rows[2][1] = m21;
    rows[2][2] = m22;
    rows[2][3] = m23;

    rows[3][0] = m30;
    rows[3][1] = m31;
    rows[3][2] = m32;
    rows[3][3] = m33;
  }

  static Mat4 Identity()
  {
    Mat4 r = {};

    r.rows[0][0] = 1.f;
    r.rows[1][1] = 1.f;
    r.rows[2][2] = 1.f;
    r.rows[3][3] = 1.f;

    return r;
  }

  Mat4 operator+(const Mat4 &other) const
  {
    Mat4 r;

    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        r.rows[i][j] = rows[i][j] + other.rows[i][j];
      }
    }

    return r;
  }

  Mat4 operator-(const Mat4 &other) const
  {
    Mat4 r;

    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        r.rows[i][j] = rows[i][j] - other.rows[i][j];
      }
    }

    return r;
  }

  Mat4 operator*(float s) const
  {
    Mat4 r;

    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        r.rows[i][j] = rows[i][j] * s;
      }
    }

    return r;
  }

  Mat4 operator*(const Mat4 &other) const
  {
    Mat4 r = {};

    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        for (int k = 0; k < 4; ++k)
        {
          r.rows[i][j] += rows[i][k] * other.rows[k][j];
        }
      }
    }

    return r;
  }

  Mat4 &operator+=(const Mat4 &other)
  {
    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        rows[i][j] += other.rows[i][j];
      }
    }

    return *this;
  }

  Mat4 &operator-=(const Mat4 &other)
  {
    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        rows[i][j] -= other.rows[i][j];
      }
    }

    return *this;
  }

  Mat4 &operator*=(float s)
  {
    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        rows[i][j] *= s;
      }
    }

    return *this;
  }

  void Store(float *pOut) const
  {
    for (int i = 0; i < 4; ++i)
    {
      for (int j = 0; j < 4; ++j)
      {
        pOut[i * 4 + j] = rows[i][j];
      }
    }
  }

  const float *operator[](int row) const
  {
    ASSERT(row >= 0 && row < 4);
    return rows[row];
  }

  float *operator[](int row)
  {
    ASSERT(row >= 0 && row < 4);
    return rows[row];
  }
};
} // namespace GPUMath