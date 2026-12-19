#pragma once

#include <cmath>
#include <stdexcept>

#include <Math/Vector3.h>

struct Quaternion
{
  float x;
  float y;
  float z;
  float w;

  constexpr Quaternion() : x(0.f), y(0.f), z(0.f), w(1.f)
  {
  }
  constexpr Quaternion(float x, float y, float z, float w)
      : x(x), y(y), z(z), w(w)
  {
  }

  static constexpr Quaternion Identity()
  {
    return Quaternion(0.f, 0.f, 0.f, 1.f);
  }

  static bool TryFromAxisAngle(const Vector3 &axis, float radians,
                               Quaternion &out)
  {
    const float axisLengthSq = Vector3::Dot(axis, axis);
    if (!std::isfinite(axisLengthSq) || axisLengthSq <= 1e-12f ||
        !std::isfinite(radians))
    {
      return false;
    }

    const float invAxisLength = 1.f / std::sqrt(axisLengthSq);
    const float halfAngle = radians * .5f;
    const float sinHalf = std::sin(halfAngle);

    out = Quaternion(axis.x * invAxisLength * sinHalf,
                     axis.y * invAxisLength * sinHalf,
                     axis.z * invAxisLength * sinHalf, std::cos(halfAngle));
    return true;
  }

  static Quaternion FromEulerXYZ(const Vector3 &radians)
  {
    const float halfX = radians.x * .5f;
    const float halfY = radians.y * .5f;
    const float halfZ = radians.z * .5f;

    const Quaternion xRotation(std::sin(halfX), 0.f, 0.f, std::cos(halfX));
    const Quaternion yRotation(0.f, std::sin(halfY), 0.f, std::cos(halfY));
    const Quaternion zRotation(0.f, 0.f, std::sin(halfZ), std::cos(halfZ));
    return zRotation * yRotation * xRotation;
  }

  static float Dot(const Quaternion &a, const Quaternion &b)
  {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
  }

  float LengthSquared() const
  {
    return Dot(*this, *this);
  }

  bool TryNormalize(Quaternion &out) const
  {
    const float lengthSq = LengthSquared();
    if (!std::isfinite(lengthSq) || lengthSq <= 1e-12f)
    {
      return false;
    }

    const float invLength = 1.f / std::sqrt(lengthSq);
    out =
        Quaternion(x * invLength, y * invLength, z * invLength, w * invLength);
    return true;
  }

  Quaternion Conjugate() const
  {
    return Quaternion(-x, -y, -z, w);
  }

  bool TryInverse(Quaternion &out) const
  {
    const float lengthSq = LengthSquared();
    if (!std::isfinite(lengthSq) || lengthSq <= 1e-12f)
    {
      return false;
    }

    const float invLengthSq = 1.f / lengthSq;
    const Quaternion conjugate = Conjugate();
    out = Quaternion(conjugate.x * invLengthSq, conjugate.y * invLengthSq,
                     conjugate.z * invLengthSq, conjugate.w * invLengthSq);
    return true;
  }

  bool TryRotate(const Vector3 &vector, Vector3 &out) const
  {
    Quaternion unit;
    if (!TryNormalize(unit))
    {
      return false;
    }

    const Vector3 imaginary(unit.x, unit.y, unit.z);
    const Vector3 t = Vector3::Cross(imaginary, vector) * 2.f;
    out = vector + t * unit.w + Vector3::Cross(imaginary, t);
    return true;
  }

  Vector3 operator*(const Vector3 &vector) const
  {
    Vector3 rotated;
    if (!TryRotate(vector, rotated))
    {
      throw std::domain_error(
          "Cannot rotate a vector with an invalid quaternion");
    }
    return rotated;
  }

  bool TryToEulerXYZ(Vector3 &out) const
  {
    Quaternion unit;
    if (!TryNormalize(unit))
    {
      return false;
    }

    const float sinPitch = 2.f * (unit.w * unit.y - unit.z * unit.x);
    const float pitch =
        sinPitch >= 1.f
            ? 1.57079632679f
            : (sinPitch <= -1.f ? -1.57079632679f : std::asin(sinPitch));

    out = Vector3(std::atan2(2.f * (unit.w * unit.x + unit.y * unit.z),
                             1.f - 2.f * (unit.x * unit.x + unit.y * unit.y)),
                  pitch,
                  std::atan2(2.f * (unit.w * unit.z + unit.x * unit.y),
                             1.f - 2.f * (unit.y * unit.y + unit.z * unit.z)));
    return true;
  }

  static bool Slerp(const Quaternion &a, const Quaternion &b, float t,
                    Quaternion &out)
  {
    Quaternion start;
    Quaternion end;
    if (!a.TryNormalize(start) || !b.TryNormalize(end) || !std::isfinite(t))
    {
      return false;
    }

    float dot = Dot(start, end);
    if (dot < 0.f)
    {
      end = Quaternion(-end.x, -end.y, -end.z, -end.w);
      dot = -dot;
    }

    Quaternion result;
    if (dot > .9995f)
    {
      result = Quaternion(
          start.x + t * (end.x - start.x), start.y + t * (end.y - start.y),
          start.z + t * (end.z - start.z), start.w + t * (end.w - start.w));
    }
    else
    {
      const float angle = std::acos(dot);
      const float sinAngle = std::sin(angle);
      const float startWeight = std::sin((1.f - t) * angle) / sinAngle;
      const float endWeight = std::sin(t * angle) / sinAngle;
      result = Quaternion(start.x * startWeight + end.x * endWeight,
                          start.y * startWeight + end.y * endWeight,
                          start.z * startWeight + end.z * endWeight,
                          start.w * startWeight + end.w * endWeight);
    }

    return result.TryNormalize(out);
  }

  Quaternion operator*(const Quaternion &other) const
  {
    return Quaternion(w * other.x + x * other.w + y * other.z - z * other.y,
                      w * other.y - x * other.z + y * other.w + z * other.x,
                      w * other.z + x * other.y - y * other.x + z * other.w,
                      w * other.w - x * other.x - y * other.y - z * other.z);
  }

  Quaternion operator+(const Quaternion &other) const
  {
    return Quaternion(x + other.x, y + other.y, z + other.z, w + other.w);
  }

  Quaternion operator-(const Quaternion &other) const
  {
    return Quaternion(x - other.x, y - other.y, z - other.z, w - other.w);
  }

  Quaternion operator*(float scalar) const
  {
    return Quaternion(x * scalar, y * scalar, z * scalar, w * scalar);
  }
};

inline Quaternion operator*(float scalar, const Quaternion &quaternion)
{
  return quaternion * scalar;
}
