#include "Math/Vector4.h"
#include "Math/Vector3.h"

Vector4::Vector4(float x, float y, float z, float w) {
    this->x = x;
    this->y = y;
    this->z = z;
    this->w = w;
}

Vector4::Vector4(const Vector3& v, float w) {
    this->x = v.x;
    this->y = v.y;
    this->z = v.z;
    this->w = w;
}

Vector4
Vector4::operator+(const Vector4& v) const {
    return Vector4{ x + v.x, y + v.y, z + v.z, w + v.w };
}

Vector4
Vector4::operator-(const Vector4& v) const {
    return Vector4{ x - v.x, y - v.y, z - v.z, w - v.w };
}

Vector4
Vector4::operator*(const Vector4& v) const {
    return Vector4{ x * v.x, y * v.y, z * v.z, w * v.w };
}

Vector4
Vector4::operator/(const Vector4& v) const {
    return Vector4{ x / v.x, y / v.y, z / v.z, w / v.w };
}

Vector4
Vector4::operator+(float value) const {
    return Vector4{ x + value, y + value, z + value, w + value };
}

Vector4
Vector4::operator-(float value) const {
    return Vector4{ x - value, y - value, z - value, w - value };
}

Vector4
Vector4::operator*(float value) const {
    return Vector4{ x * value, y * value, z * value, w * value };
}

Vector4
Vector4::operator/(float value) const {
    return Vector4{ x / value, y / value, z / value, w / value };
}

Vector4 
Vector4::operator+=(const Vector4& v) {
    x += v.x;
    y += v.y;
    z += v.z;
    w += v.w;
    return *this;
}

Vector4
Vector4::operator-=(const Vector4& v) {
    x -= v.x;
    y -= v.y;
    z -= v.z;
    w -= v.w;
    return *this;
}

Vector4 
Vector4::operator*=(const Vector4& v) {
    x *= v.x;
    y *= v.y;
    z *= v.z;
    w *= v.w;
    return *this;
}

Vector4 
Vector4::operator/=(const Vector4& v) {
    x /= v.x;
    y /= v.y;
    z /= v.z;
    w /= v.w;
    return *this;
}

Vector4 
Vector4::operator+=(float value) {
    x += value;
    y += value;
    z += value;
    w += value;
    return *this;
}

Vector4
Vector4::operator-=(float value) {
    x -= value;
    y -= value;
    z -= value;
    w -= value;
    return *this;
}

Vector4
Vector4::operator*=(float value) {
    x *= value;
    y *= value;
    z *= value;
    w *= value;
    return *this;
}

Vector4 
Vector4::operator/=(float value) {
    const float inv = 1.f / value;
    x *= inv;
    y *= inv;
    z *= inv;
    w *= inv;
    return *this;
}