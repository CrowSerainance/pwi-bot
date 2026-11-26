#pragma once

#include <cmath>

struct Vector2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vector3() = default;
    Vector3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vector3 operator+(const Vector3& rhs) const {
        return Vector3(x + rhs.x, y + rhs.y, z + rhs.z);
    }

    Vector3 operator-(const Vector3& rhs) const {
        return Vector3(x - rhs.x, y - rhs.y, z - rhs.z);
    }

    Vector3 operator*(float rhs) const {
        return Vector3(x * rhs, y * rhs, z * rhs);
    }

    Vector3 operator/(float rhs) const {
        if (rhs == 0.0f) return Vector3(0.0f, 0.0f, 0.0f);
        return Vector3(x / rhs, y / rhs, z / rhs);
    }

    Vector3& operator+=(const Vector3& rhs) {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }

    Vector3& operator-=(const Vector3& rhs) {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }

    float length() const {
        return std::sqrt(x * x + y * y + z * z);
    }

    Vector3 normalize() const {
        const float len = length();
        if (len <= 0.0f) return Vector3(0.0f, 0.0f, 0.0f);
        return *this * (1.0f / len);
    }

    float distance(const Vector3& rhs) const {
        return (*this - rhs).length();
    }
};
