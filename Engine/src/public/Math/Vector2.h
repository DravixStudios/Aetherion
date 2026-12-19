#pragma once

#include <cmath>

struct Vector2
{
  float x, y;

  Vector2() : x(0.f), y(0.f)
  {
  }
  Vector2(const Vector2 &v) = default;
  Vector2(float x, float y);
  Vector2(float s);

  Vector2 operator+(const Vector2 &v) const;
  Vector2 operator-(const Vector2 &v) const;
  Vector2 operator*(const Vector2 &v) const;
  Vector2 operator/(const Vector2 &v) const;

  Vector2 operator+(float value) const;
  Vector2 operator-(float value) const;
  Vector2 operator*(float value) const;
  Vector2 operator/(float value) const;

  Vector2 &operator+=(const Vector2 &v);
  Vector2 &operator-=(const Vector2 &v);
  Vector2 &operator*=(const Vector2 &v);
  Vector2 &operator/=(const Vector2 &v);

  Vector2 &operator+=(float value);
  Vector2 &operator-=(float value);
  Vector2 &operator*=(float value);
  Vector2 &operator/=(float value);

  static float Dot(const Vector2 &a, const Vector2 &b)
  {
    return a.x * b.x + a.y * b.y;
  }

  static Vector2 Normalize(const Vector2 &v)
  {
    const float lengthSq = Dot(v, v);
    if (lengthSq <= 1e-16f)
    {
      return Vector2(0.f, 0.f);
    }

    const float invLength = 1.f / std::sqrt(lengthSq);
    return Vector2(v.x * invLength, v.y * invLength);
  }

  static float Length(const Vector2 &v)
  {
    return std::sqrt(Dot(v, v));
  }

  static Vector2 Round(const Vector2 &v)
  {
    return Vector2(std::round(v.x), std::round(v.y));
  }

  static float Distance(const Vector2 &a, const Vector2 &b)
  {
    return Length(a - b);
  }
};
