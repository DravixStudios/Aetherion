#pragma once
#include <iostream>

/* Our Vector3 structure */
struct Vector3 {
	/* XYZ */
	float x, y, z;

	/* Constructors */
	Vector3() : x(0.f), y(0.f), z(0.f) {}
	Vector3(const Vector3& v);
	Vector3(float x, float y, float z);
	Vector3(float s);

	/* Operator overloadings */
	Vector3 operator+(const Vector3& v) const;
	Vector3 operator-(const Vector3& v) const;
	Vector3 operator*(const Vector3& v) const;
	Vector3 operator/(const Vector3& v) const;

	Vector3 operator+(float value) const;
	Vector3 operator-(float value) const;
	Vector3 operator*(float value) const;
	Vector3 operator/(float value) const;

	Vector3& operator+=(const Vector3& v);
	Vector3& operator-=(const Vector3& v);
	Vector3& operator*=(const Vector3& v);
	Vector3& operator/=(const Vector3& v);

	Vector3& operator+=(float value);
	Vector3& operator-=(float value);
	Vector3& operator*=(float value);
	Vector3& operator/=(float value);

	static float 
	Dot(const Vector3& a, const Vector3& b) {
		return a.x * b.x + a.y * b.y + a.z * b.z;
	}

	static Vector3
	Cross(const Vector3& a, const Vector3& b) {
		return Vector3(
			a.y * b.z - a.z * b.y,
			a.z * b.x - a.x * b.z,
			a.x * b.y - a.y * b.x
		);
	}

	static Vector3
	Normalize(const Vector3& v) {
		const float lenSq = Dot(v, v);
		if (lenSq <= 1e16f) {
			return Vector3(0.f, 0.f, 0.f);
		}

		const float invLen = 1.f / std::sqrt(lenSq);
		return Vector3(v.x * invLen, v.y * invLen, v.z * invLen);
	}

	static float
	DistanceSq(const Vector3& a, const Vector3& b) {
		const Vector3 d = a - b;
		return Dot(a, b);
	}

	static float
	Distance(const Vector3& a, const Vector3& b) {
		return std::sqrt(DistanceSq(a, b));
	}
};