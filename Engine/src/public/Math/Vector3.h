#pragma once
#include <cmath>
#include <iostream>

struct Vector4;

/* Our Vector3 structure */
struct Vector3
{
  /* XYZ */
  float x, y, z;

  /* Constructors */
  Vector3() : x(0.f), y(0.f), z(0.f)
  {
  }
  Vector3(const Vector3 &v) = default;
  Vector3(float x, float y, float z);
  Vector3(float s);

  explicit Vector3(const Vector4 &v);

  /* Operator overloadings */
  Vector3 operator+(const Vector3 &v) const;
  Vector3 operator-(const Vector3 &v) const;
  Vector3 operator*(const Vector3 &v) const;
  Vector3 operator/(const Vector3 &v) const;

  Vector3 operator+(float value) const;
  Vector3 operator-(float value) const;
  Vector3 operator*(float value) const;
  Vector3 operator/(float value) const;

  Vector3 &operator+=(const Vector3 &v);
  Vector3 &operator-=(const Vector3 &v);
  Vector3 &operator*=(const Vector3 &v);
  Vector3 &operator/=(const Vector3 &v);

  Vector3 &operator+=(float value);
  Vector3 &operator-=(float value);
  Vector3 &operator*=(float value);
  Vector3 &operator/=(float value);

  static float Dot(const Vector3 &a, const Vector3 &b)
  {
    return a.x * b.x + a.y * b.y + a.z * b.z;
  }

  static Vector3 Cross(const Vector3 &a, const Vector3 &b)
  {
    return Vector3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
                   a.x * b.y - a.y * b.x);
  }

  static Vector3 Normalize(const Vector3 &v)
  {
    const float lenSq = Dot(v, v);
    if (!std::isfinite(lenSq) || lenSq <= 1e-16f)
    {
      return Vector3(0.f, 0.f, 0.f);
    }

    const float invLen = 1.f / std::sqrt(lenSq);
    return Vector3(v.x * invLen, v.y * invLen, v.z * invLen);
  }

  static float Length(const Vector3 &v)
  {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  }

  static Vector3 Round(const Vector3 &v)
  {
    return Vector3(std::round(v.x), std::round(v.y), std::round(v.z));
  }

  static float Distance(const Vector3 &a, const Vector3 &b)
  {
    return Length(a - b);
  }
};