#include "Math/Vector2.h"

Vector2::Vector2(float x, float y)
{
  this->x = x;
  this->y = y;
}

Vector2::Vector2(float s)
{
  x = s;
  y = s;
}

Vector2 Vector2::operator+(const Vector2 &v) const
{
  return Vector2(x + v.x, y + v.y);
}

Vector2 Vector2::operator-(const Vector2 &v) const
{
  return Vector2(x - v.x, y - v.y);
}

Vector2 Vector2::operator*(const Vector2 &v) const
{
  return Vector2(x * v.x, y * v.y);
}

Vector2 Vector2::operator/(const Vector2 &v) const
{
  return Vector2(x / v.x, y / v.y);
}

Vector2 Vector2::operator+(float value) const
{
  return Vector2(x + value, y + value);
}

Vector2 Vector2::operator-(float value) const
{
  return Vector2(x - value, y - value);
}

Vector2 Vector2::operator*(float value) const
{
  return Vector2(x * value, y * value);
}

Vector2 Vector2::operator/(float value) const
{
  return Vector2(x / value, y / value);
}

Vector2 &Vector2::operator+=(const Vector2 &v)
{
  x += v.x;
  y += v.y;
  return *this;
}

Vector2 &Vector2::operator-=(const Vector2 &v)
{
  x -= v.x;
  y -= v.y;
  return *this;
}

Vector2 &Vector2::operator*=(const Vector2 &v)
{
  x *= v.x;
  y *= v.y;
  return *this;
}

Vector2 &Vector2::operator/=(const Vector2 &v)
{
  x /= v.x;
  y /= v.y;
  return *this;
}

Vector2 &Vector2::operator+=(float value)
{
  x += value;
  y += value;
  return *this;
}

Vector2 &Vector2::operator-=(float value)
{
  x -= value;
  y -= value;
  return *this;
}

Vector2 &Vector2::operator*=(float value)
{
  x *= value;
  y *= value;
  return *this;
}

Vector2 &Vector2::operator/=(float value)
{
  const float inv = 1.f / value;
  x *= inv;
  y *= inv;
  return *this;
}
