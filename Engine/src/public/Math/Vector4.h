#pragma once
#include <iostream>

struct Vector3;

struct Vector4
{
  /* XYZW */
  float x, y, z, w;

  /* Constructors */
  Vector4() = default;
  Vector4(float xyzw) : x(xyzw), y(xyzw), z(xyzw), w(xyzw)
  {
  }
  Vector4(const Vector4 &) = default;
  Vector4(const Vector3 &v, float w);
  Vector4 &operator=(const Vector4 &) = default;

  Vector4(float x, float y, float z, float w);

  /* Operator overloadings */
  Vector4 operator+(const Vector4 &v) const;
  Vector4 operator-(const Vector4 &v) const;
  Vector4 operator*(const Vector4 &v) const;
  Vector4 operator/(const Vector4 &v) const;

  Vector4 operator+(float value) const;
  Vector4 operator-(float value) const;
  Vector4 operator*(float value) const;
  Vector4 operator/(float value) const;

  Vector4 operator+=(const Vector4 &v);
  Vector4 operator-=(const Vector4 &v);
  Vector4 operator*=(const Vector4 &v);
  Vector4 operator/=(const Vector4 &v);

  Vector4 operator+=(float value);
  Vector4 operator-=(float value);
  Vector4 operator*=(float value);
  Vector4 operator/=(float value);

  static float Length(const Vector4 &v)
  {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z + v.w * v.w);
  }

  static Vector4 Round(const Vector4 &v)
  {
    return Vector4(std::round(v.x), std::round(v.y), std::round(v.z),
                   std::round(v.w));
  }

  static float Distance(const Vector4 &a, const Vector4 &b)
  {
    return Length(a - b);
  }
};