#include "Math/Vector3.h"
#include "Math/Vector4.h"

Vector3::Vector3(const Vector3& v) {
    this->x = v.x;
    this->y = v.y;
    this->z= v.z;
}

Vector3::Vector3(float x, float y, float z) {
    this->x = x;
    this->y = y;
    this->z = z;
}

Vector3::Vector3(float s) {
    this->x = s;
    this->y = s;
    this->z = s;
}

Vector3::Vector3(const Vector4& v) {
    if (std::fabs(v.w) > 1e-8f) {
        const float invW = 1.f / v.w;
        x = v.x * invW;
        y = v.y * invW;
        z = v.z * invW;
    }
    else {
        x = v.x;
        y = v.y;
        z = v.z;
    }
}

Vector3 
Vector3::operator+(const Vector3& v) const {
    return Vector3{ x + v.x, y + v.y, z + v.z };
}

Vector3 
Vector3::operator-(const Vector3& v) const {
    return Vector3{ x - v.x, y - v.y, z - v.z };
}

Vector3 
Vector3::operator*(const Vector3& v) const {
    return Vector3{ x * v.x, y * v.y, z * v.z };
}

Vector3 
Vector3::operator/(const Vector3& v) const {
    return Vector3{ x / v.x, y / v.y, z / v.z };
}

Vector3
Vector3::operator+(float value) const {
    return Vector3{ x + value, y + value, z + value };
}

Vector3 
Vector3::operator-(float value) const {
    return Vector3{ x - value, y - value, z - value };
}

Vector3 
Vector3::operator*(float value) const {
    return Vector3{ x * value, y * value, z * value };
}

Vector3 
Vector3::operator/(float value) const {
    return Vector3{ x / value, y / value, z / value };
}

Vector3& 
Vector3::operator+=(const Vector3& v) {
    x += v.x;
    y += v.y;
    z += v.z;
    return *this;
}


Vector3& Vector3::operator-=(const Vector3& v) {
    x -= v.x;
    y -= v.y;
    z -= v.z;
    return *this;
}

Vector3& 
Vector3::operator*=(const Vector3& v) {
    x *= v.x;
    y *= v.y;
    z *= v.z;
    return *this;
}

Vector3& 
Vector3::operator/=(const Vector3& v) {
    x /= v.x;
    y /= v.y;
    z /= v.z;
    return *this;
}

Vector3& 
Vector3::operator+=(float value) {
    x += value;
    y += value;
    z += value;
    return *this;
}

Vector3& 
Vector3::operator-=(float value) {
    x -= value;
    y -= value;
    z -= value;
    return *this;
}

Vector3& 
Vector3::operator*=(float value) {
    x *= value;
    y *= value;
    z *= value;
    return *this;
}

Vector3& 
Vector3::operator/=(float value) {
    const float inv = 1.f / value;
    x *= inv;
    y *= inv;
    z *= inv;
    return *this;
}

