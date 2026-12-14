#pragma once
#define _USE_MATH_DEFINES
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <string>
#include "GamesEngineeringBase.h"

#define SQ(x)((x)*(x))

template<typename T>
static T lerp(const T a, const T b, float t)
{
    return a * (1.0f - t) + (b * t);
}

class Vec3
{
public:
    union
    {
        float v[3];
        struct { float x, y, z; };
    };
    Vec3()
        : x(0.0f), y(0.0f), z(0.0f)
    {

    }
    Vec3(float x_, float y_, float z_)
        : x(x_), y(y_), z(z_)
    {

    }

    Vec3 operator+(const Vec3& pVec) const
    {
        return Vec3(v[0] + pVec.v[0], v[1] + pVec.v[1], v[2] + pVec.v[2]);
    }
    Vec3 operator+(const float val) const
    {
        return Vec3(v[0] + val, v[1] + val, v[2] + val);
    }
    Vec3 operator-() const
    {
        return Vec3(-v[0], -v[1], -v[2]);
    }
    Vec3 operator-(const Vec3& pVec) const
    {
        return Vec3(v[0] - pVec.v[0], v[1] - pVec.v[1], v[2] - pVec.v[2]);
    }
    Vec3 operator-(const float val) const
    {
        return Vec3(v[0] - val, v[1] - val, v[2] - val);
    }
    Vec3 operator*(const Vec3& pVec) const
    {
        return Vec3(v[0] * pVec.v[0], v[1] * pVec.v[1], v[2] * pVec.v[2]);
    }
    Vec3 operator*(const float val) const
    {
        return Vec3(v[0] * val, v[1] * val, v[2] * val);
    }
    Vec3 operator/(const Vec3& pVec) const
    {
        return Vec3(v[0] / pVec.v[0], v[1] / pVec.v[1], v[2] / pVec.v[2]);
    }
    Vec3 operator/(const float val) const
    {
        return Vec3(v[0] / val, v[1] / val, v[2] / val);
    }
    Vec3& operator+=(const Vec3& pVec)
    {
        v[0] += pVec.v[0];
        v[1] += pVec.v[1];
        v[2] += pVec.v[2];
        return *this;
    }
    Vec3& operator+=(const float val)
    {
        v[0] += val;
        v[1] += val;
        v[2] += val;
        return *this;
    }
    Vec3& operator-=(const Vec3& pVec)
    {
        v[0] -= pVec.v[0];
        v[1] -= pVec.v[1];
        v[2] -= pVec.v[2];
        return *this;
    }
    Vec3& operator-=(const float val)
    {
        v[0] -= val;
        v[1] -= val;
        v[2] -= val;
        return *this;
    }
    Vec3& operator*=(const Vec3& pVec)
    {
        v[0] *= pVec.v[0];
        v[1] *= pVec.v[1];
        v[2] *= pVec.v[2];
        return *this;
    }
    Vec3& operator*=(const float val)
    {
        v[0] *= val;
        v[1] *= val;
        v[2] *= val;
        return *this;
    }
    Vec3& operator/=(const Vec3& pVec)
    {
        v[0] /= pVec.v[0];
        v[1] /= pVec.v[1];
        v[2] /= pVec.v[2];
        return *this;
    }
    Vec3& operator/=(const float val)
    {
        v[0] /= val;
        v[1] /= val;
        v[2] /= val;
        return *this;
    }

    float length() const
    {
        return static_cast<float>(std::hypot(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)));
    }
    float lengthSquare() const
    {
        return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    }
    Vec3 normalize() const
    {
        const double magnitude = std::hypot(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z));
        if (magnitude == 0.0 || !std::isfinite(magnitude))
            throw std::runtime_error("Cannot normalize a zero or non-finite Vec3");
        return Vec3(static_cast<float>(x / magnitude), static_cast<float>(y / magnitude), static_cast<float>(z / magnitude));
    }
    float normalize_GetLength()
    {
        const double magnitude = std::hypot(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z));
        if (magnitude == 0.0 || !std::isfinite(magnitude))
            throw std::runtime_error("Cannot normalize a zero or non-finite Vec3");
        x = static_cast<float>(x / magnitude);
        y = static_cast<float>(y / magnitude);
        z = static_cast<float>(z / magnitude);
        return static_cast<float>(magnitude);
    }
    float Dot(const Vec3& pVec) const
    {
        return v[0] * pVec.v[0] + v[1] * pVec.v[1] + v[2] * pVec.v[2];
    }
    Vec3 Cross(const Vec3& v1) const
    {
        return Vec3(
            v1.v[1] * v[2] - v1.v[2] * v[1],
            v1.v[2] * v[0] - v1.v[0] * v[2],
            v1.v[0] * v[1] - v1.v[1] * v[0]);
    }
    Vec3 Max(const Vec3& v1, const Vec3& v2)
    {
        return Vec3(
            std::max(v1.v[0], v2.v[0]),
            std::max(v1.v[1], v2.v[1]),
            std::max(v1.v[2], v2.v[2]));
    }
    float Max() const
    {
        return std::max(x, std::max(y, z));
    }
    Vec3 Min(const Vec3& v1, const Vec3& v2)
    {
        return Vec3(
            std::min(v1.v[0], v2.v[0]),
            std::min(v1.v[1], v2.v[1]),
            std::min(v1.v[2], v2.v[2]));
    }
    float Min() const
    {
        return std::min(x, std::min(y, z));
    }
    std::string toString() const
    {
        return "(" + std::to_string(x) + ", " + std::to_string(y) + ", " + std::to_string(z) + ")";
    }
};

class Vec4
{
public:
    union
    {
        float v[4];
        struct { float x, y, z, w; };
    };

    Vec4()
        :x(0.0f),y(0.0f),z(0.0f),w(1.0f)
    {

    }
    Vec4(float x_, float y_, float z_, float w_ = 1.0f)
        :x(x_),y(y_),z(z_),w(w_)
    {

    }
    Vec4(const Vec3& pVec)
        :x(pVec.x), y(pVec.y), z(pVec.z), w(1.0f)
    {

    }

    Vec4 operator+(const Vec4& pVec) const
    {
        return Vec4(v[0] + pVec.v[0], v[1] + pVec.v[1], v[2] + pVec.v[2], v[3] + pVec.v[3]);
    }
    Vec4 operator+(const float val) const
    {
        return Vec4(v[0] + val, v[1] + val, v[2] + val, v[3] + val);
    }
    Vec4 operator-() const
    {
        return Vec4(-v[0], -v[1], -v[2], -v[3]);
    }
    Vec4 operator-(const Vec4& pVec) const
    {
        return Vec4(v[0] - pVec.v[0], v[1] - pVec.v[1], v[2] - pVec.v[2], v[3] - pVec.v[3]);
    }
    Vec4 operator-(const float val) const
    {
        return Vec4(v[0] - val, v[1] - val, v[2] - val, v[3] - val);
    }
    Vec4 operator*(const Vec4& pVec) const
    {
        return Vec4(v[0] * pVec.v[0], v[1] * pVec.v[1], v[2] * pVec.v[2], v[3] * pVec.v[3]);
    }
    Vec4 operator*(const float val) const
    {
        return Vec4(v[0] * val, v[1] * val, v[2] * val, v[3] * val);
    }
    Vec4 operator/(const Vec4& pVec) const
    {
        return Vec4(v[0] / pVec.v[0], v[1] / pVec.v[1], v[2] / pVec.v[2], v[3] / pVec.v[3]);
    }
    Vec4 operator/(const float val) const
    {
        return Vec4(v[0] / val, v[1] / val, v[2] / val, v[3] / val);
    }
    Vec4& operator+=(const Vec4& pVec)
    {
        v[0] += pVec.v[0];
        v[1] += pVec.v[1];
        v[2] += pVec.v[2];
        v[3] += pVec.v[3];
        return *this;
    }
    Vec4& operator+=(const float val)
    {
        v[0] += val;
        v[1] += val;
        v[2] += val;
        v[3] += val;
        return *this;
    }
    Vec4& operator-=(const Vec4& pVec)
    {
        v[0] -= pVec.v[0];
        v[1] -= pVec.v[1];
        v[2] -= pVec.v[2];
        v[3] -= pVec.v[3];
        return *this;
    }
    Vec4& operator-=(const float val)
    {
        v[0] -= val;
        v[1] -= val;
        v[2] -= val;
        v[3] -= val;
        return *this;
    }
    Vec4& operator*=(const Vec4& pVec)
    {
        v[0] *= pVec.v[0];
        v[1] *= pVec.v[1];
        v[2] *= pVec.v[2];
        v[3] *= pVec.v[3];
        return *this;
    }
    Vec4& operator*=(const float val)
    {
        v[0] *= val;
        v[1] *= val;
        v[2] *= val;
        v[3] *= val;
        return *this;
    }
    Vec4& operator/=(const Vec4& pVec)
    {
        v[0] /= pVec.v[0];
        v[1] /= pVec.v[1];
        v[2] /= pVec.v[2];
        v[3] /= pVec.v[3];
        return *this;
    }
    Vec4& operator/=(const float val)
    {
        v[0] /= val;
        v[1] /= val;
        v[2] /= val;
        v[3] /= val;
        return *this;
    }

    float length() const
    {
        return static_cast<float>(std::hypot(std::hypot(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)), static_cast<double>(w)));
    }
    float lengthSquare() const
    {
        return v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
    }
    Vec4 normalize() const
    {
        const double magnitude = std::hypot(std::hypot(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)), static_cast<double>(w));
        if (magnitude == 0.0 || !std::isfinite(magnitude))
            throw std::runtime_error("Cannot normalize a zero or non-finite Vec4");
        return Vec4(static_cast<float>(x / magnitude), static_cast<float>(y / magnitude), static_cast<float>(z / magnitude), static_cast<float>(w / magnitude));
    }
    float normalize_GetLength()
    {
        const double magnitude = std::hypot(std::hypot(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)), static_cast<double>(w));
        if (magnitude == 0.0 || !std::isfinite(magnitude))
            throw std::runtime_error("Cannot normalize a zero or non-finite Vec4");
        x = static_cast<float>(x / magnitude);
        y = static_cast<float>(y / magnitude);
        z = static_cast<float>(z / magnitude);
        w = static_cast<float>(w / magnitude);
        return static_cast<float>(magnitude);
    }
    float Dot(const Vec4& pVec) const
    {
        return v[0] * pVec.v[0] + v[1] * pVec.v[1] + v[2] * pVec.v[2] + v[3] * pVec.v[3];
    }
    Vec4 Max(const Vec4& v1, const Vec4& v2)
    {
        return Vec4(
            std::max(v1.v[0], v2.v[0]),
            std::max(v1.v[1], v2.v[1]),
            std::max(v1.v[2], v2.v[2]),
            std::max(v1.v[3], v2.v[3]));
    }
    float Max() const
    {
        return std::max(std::max(x, y), std::max(z, w));
    }
    Vec4 Min(const Vec4& v1, const Vec4& v2)
    {
        return Vec4(
            std::min(v1.v[0], v2.v[0]),
            std::min(v1.v[1], v2.v[1]),
            std::min(v1.v[2], v2.v[2]),
            std::min(v1.v[3], v2.v[3]));
    }
    float Min() const
    {
        return std::min(std::min(x, y), std::min(z, w));
    }
    std::string toString() const
    {
        return "(" + std::to_string(x) + ", " + std::to_string(y) + ", " + std::to_string(z) + ", " + std::to_string(w) + ")";
    }
    bool divideByW()
    {
        if (w == 0.0f || !std::isfinite(w))
            return false;
        const float inverseW = 1.0f / w;
        const float dividedX = x * inverseW;
        const float dividedY = y * inverseW;
        const float dividedZ = z * inverseW;
        if (!std::isfinite(inverseW) || !std::isfinite(dividedX) ||
            !std::isfinite(dividedY) || !std::isfinite(dividedZ))
            return false;

        x = dividedX;
        y = dividedY;
        z = dividedZ;
        w = inverseW;
        return true;
    }
};

class Matrix
{
public:
    union
    {
        float a[4][4];
        float m[16];
    };
    Matrix()
    {
        identity();
    }
    Matrix(const float m_[16])
    {
        for (int i = 0;i < 4;i++)
        {
            for (int j = 0;j < 4;j++)
            {
                a[i][j] = m_[i * 4 + j];
            }
        }
    }
    void identity()
    {
        for (int i = 0;i < 4;i++)
        {
            for (int j = 0;j < 4;j++)
            {
                a[i][j] = (i == j) ? 1.0f : 0.0f;
            }
        }
    }
    float& operator[] (int index)
    {
        return m[index];
    }
    Vec4 mul(const Vec4& v) const
    {
        return Vec4(
            (v.x * m[0] + v.y * m[1] + v.z * m[2] + v.w * m[3]),
            (v.x * m[4] + v.y * m[5] + v.z * m[6] + v.w * m[7]),
            (v.x * m[8] + v.y * m[9] + v.z * m[10] + v.w * m[11]),
            (v.x * m[12] + v.y * m[13] + v.z * m[14] + v.w * m[15])
        );
    }
    Vec3 mulPoint(const Vec3& v)
    {
        return Vec3(
            (v.x * m[0] + v.y * m[1] + v.z * m[2]) + m[3],
            (v.x * m[4] + v.y * m[5] + v.z * m[6]) + m[7],
            (v.x * m[8] + v.y * m[9] + v.z * m[10]) + m[11]
        );
    }
    Vec3 mulVec(const Vec3& v)
    {
        return Vec3(
            (v.x * m[0] + v.y * m[1] + v.z * m[2]),
            (v.x * m[4] + v.y * m[5] + v.z * m[6]),
            (v.x * m[8] + v.y * m[9] + v.z * m[10])
        );
    }
    Matrix mul(const Matrix& matrix) const
    {
        Matrix ret;
        for (int i = 0;i < 4;i++)
        {
            for (int j = 0;j < 4;j++)
            {
                ret.a[i][j] = 0.0f;
                for (int k = 0;k < 4;k++)
                {
                    ret.a[i][j] += a[i][k] * matrix.a[k][j];
                }
            }
        }
        return ret;
    }
    Matrix operator*(const Matrix& matrix) const
    {
        return mul(matrix);
    }

    void translation(float tx,float ty,float tz)
    {
        Matrix t;
        t.a[0][3] = tx;
        t.a[1][3] = ty;
        t.a[2][3] = tz;
        *this = t * (*this);
    }
    static Matrix translation(const Vec3& v)
    {
        Matrix t;
        t.translation(v.x, v.y, v.z);
        return t;
    }
    void rotationX(float angle)
    {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        Matrix rx;
        rx.a[1][1] = c;
        rx.a[1][2] = -s;
        rx.a[2][1] = s;
        rx.a[2][2] = c;
        *this = rx * (*this);
    }
    void rotationY(float angle)
    {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        Matrix ry;
        ry.a[0][0] = c;
        ry.a[0][2] = s;
        ry.a[2][0] = -s;
        ry.a[2][2] = c;
        *this = ry * (*this);
    }
    void rotationZ(float angle)
    {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        Matrix rz;
        rz.a[0][0] = c;
        rz.a[0][1] = -s;
        rz.a[1][0] = s;
        rz.a[1][1] = c;
        *this = rz * (*this);
    }
    void scaling(float sx,float sy,float sz)
    {
        Matrix s;
        s.a[0][0] = sx;
        s.a[1][1] = sy;
        s.a[2][2] = sz;
        *this = s * (*this);
    }
    static Matrix scaling(const Vec3& v)
    {
        Matrix s;
        s.scaling(v.x, v.y, v.z);
        return s;
    }
    Matrix transpose() const
    {
        Matrix ts;
        for (int i = 0;i < 4;i++)
            for (int j = 0;j < 4;j++)
                ts.a[i][j] = a[j][i];
        return ts;
    }
    Matrix invert() const
    {
        Matrix inv;
        inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
        inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
        inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
        inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
        inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
        inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
        inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
        inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
        inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
        inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
        inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
        inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
        inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
        inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
        inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
        inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
        float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
        if (det == 0)
        {
            // Handle this case
            throw std::runtime_error("zero");
        }
        det = 1.0f / det;
        for (int i = 0; i < 16; i++)
        {
            inv[i] = inv[i] * det;
        }
        return inv;
    }

    static Matrix lookAt(const Vec3& eye, const Vec3& target, const Vec3& up)
    {
        const Vec3 forward = (target - eye).normalize();
        const Vec3 right = forward.Cross(up).normalize();
        const Vec3 cameraUp = right.Cross(forward);

        const float values[16] = {
            right.x,    right.y,    right.z,    -right.Dot(eye),
            cameraUp.x, cameraUp.y, cameraUp.z, -cameraUp.Dot(eye),
            forward.x,  forward.y,  forward.z,  -forward.Dot(eye),
            0.0f,       0.0f,       0.0f,        1.0f
        };

        return Matrix(values);
    }

    static Matrix perspective(float fovY, float aspect, float nearPlane, float farPlane)
    {
        constexpr float pi = 3.14159265358979323846f;
        if (!(fovY > 0.0f && fovY < pi && std::isfinite(aspect) && aspect > 0.0f &&
              nearPlane > 0.0f && std::isfinite(farPlane) && nearPlane < farPlane))
            throw std::invalid_argument("Invalid perspective parameters (fovY is in radians)");

        float scale = 1.0f / tan(fovY * 0.5f);
        float depthScale = farPlane / (farPlane - nearPlane);

        Matrix p;
        p.a[0][0] = scale / aspect;
        p.a[1][1] = scale;
        p.a[2][2] = depthScale;
        p.a[2][3] = -nearPlane * depthScale;
        p.a[3][2] = 1.0f;
        p.a[3][3] = 0.0f;
        return p;
    }

    bool projectToScreen(const Vec3& viewPosition, int width, int height, Vec4& screenPosition) const
    {
        if (width <= 0 || height <= 0)
            return false;
        Vec4 p = mul(Vec4(viewPosition));

        if (p.w <= 0.0f || p.z<0.0f || p.z>p.w)
            return false;
        if (!p.divideByW())
            return false;

        p.x = (p.x + 1.0f) * 0.5f * static_cast<float>(width);
        p.y = (1.0f - (p.y + 1.0f) * 0.5f) * static_cast<float>(height);
        screenPosition = p;
        return true;
    }
    
};

class ShadingFrame
{
public:
    explicit ShadingFrame(Vec3 normal)
    {
        const Vec3 n = normal.normalize();

        Vec3 uPrime(1.0f, 0.0f, 0.0f);
        if (std::abs(n.x) > 0.999f)
        {
            uPrime = Vec3(0.0f, 1.0f, 0.0f);
        }

        const Vec3 u = uPrime.Cross(n).normalize();
        const Vec3 v = u.Cross(n);

        localToWorld.a[0][0] = u.x;
        localToWorld.a[1][0] = u.y;
        localToWorld.a[2][0] = u.z;

        localToWorld.a[0][1] = v.x;
        localToWorld.a[1][1] = v.y;
        localToWorld.a[2][1] = v.z;

        localToWorld.a[0][2] = n.x;
        localToWorld.a[1][2] = n.y;
        localToWorld.a[2][2] = n.z;

        worldToLocal = localToWorld.transpose();
    }

    Vec3 toWorld(const Vec3& localDirection)
    {
        return localToWorld.mulVec(localDirection);
    }

    Vec3 toLocal(const Vec3& worldDirection)
    {
        return worldToLocal.mulVec(worldDirection);
    }

private:
    Matrix localToWorld;
    Matrix worldToLocal;
};

class SphericalCoordinate
{
public:
    union
    {
        float s[3];
        struct { float theta, phi, r; };
    };

    SphericalCoordinate()
        :theta(0.0f), phi(0.0f), r(1.0f)
    {

    }
    SphericalCoordinate(float theta_, float phi_, float r_)
        :theta(theta_), phi(phi_), r(r_)
    {

    }
    SphericalCoordinate(const Vec3& pVec)
    {
        r = pVec.length();
        if (r == 0.0f)
        {
            theta = 0.0f;
            phi = 0.0f;
            return;
        }
        float cosTheta = std::max(-1.0f, std::min(1.0f, pVec.z / r));
        theta = std::acosf(cosTheta);
        phi = std::atan2(pVec.y, pVec.x);
        
        if (phi < 0.0f)
            phi += 2.0f * 3.14159f;
    }

    Vec3 toVec3() const
    {
        return Vec3(
            r * sin(theta) * cos(phi),
            r * sin(theta) * sin(phi),
            r * cos(theta)
        );
    }

};

class Quaternion
{
public:
    union
    {
        float q[4];
        struct { float a, b, c, d; };
    };
    Quaternion()
        :a(0.0f), b(0.0f), c(0.0f), d(1.0f)
    {

    }
    Quaternion(float a_, float b_, float c_, float d_)
        :a(a_), b(b_), c(c_), d(d_)
    {

    }

    float lengthSquare() const
    {
        return a * a + b * b + c * c + d * d;
    }
    float length() const
    {
        return sqrtf(a * a + b * b + c * c + d * d);
    }
    Quaternion normalize() const
    {
        const double magnitude = std::hypot(
            std::hypot(static_cast<double>(a), static_cast<double>(b)),
            std::hypot(static_cast<double>(c), static_cast<double>(d)));
        if (magnitude == 0.0 || !std::isfinite(magnitude))
            throw std::runtime_error("Cannot normalize a zero or non-finite quaternion");
        return Quaternion(static_cast<float>(a / magnitude), static_cast<float>(b / magnitude),
                          static_cast<float>(c / magnitude), static_cast<float>(d / magnitude));
    }
    Quaternion conjugate() const
    {
        return Quaternion(-a, -b, -c, d);
    }
    Quaternion invert() const
    {
        float lenSq = lengthSquare();
        if (lenSq == 0.0f)
        {
            throw std::runtime_error("zero");
        }
        return Quaternion(-a / lenSq, -b / lenSq, -c / lenSq, d / lenSq);
    }
    Quaternion mul(const Quaternion& pQuat) const
    {
        return Quaternion(
            d * pQuat.a + a * pQuat.d + b * pQuat.c - c * pQuat.b,
            d * pQuat.b - a * pQuat.c + b * pQuat.d + c * pQuat.a,
            d * pQuat.c + a * pQuat.b - b * pQuat.a + c * pQuat.d,
            d * pQuat.d - a * pQuat.a - b * pQuat.b - c * pQuat.c
        );
    }
    Quaternion operator*(const Quaternion& pQuat) const
    {
        return mul(pQuat);
    }
    static Quaternion fromAxisAngle(Vec3 axis, float angle)
    {
        const Vec3 unitAxis = axis.normalize();
        const float halfAngle = angle * 0.5f;
        const float s = std::sin(halfAngle);
        const float c = std::cos(halfAngle);

        return Quaternion(
            unitAxis.x * s,
            unitAxis.y * s,
            unitAxis.z * s,
            c);
    }
    Vec3 rotate(const Vec3& point) const
    {
        const Quaternion p(point.x, point.y, point.z, 0.0f);
        const Quaternion rotated = (*this) * p * invert();

        return Vec3(rotated.a, rotated.b, rotated.c);
    }
    static Quaternion slerp(const Quaternion& q1, const Quaternion& q2, float t)
    {
        Quaternion start = q1.normalize();
        Quaternion end = q2.normalize();
        float dot = start.a * end.a + start.b * end.b + start.c * end.c + start.d * end.d;
        if (dot < 0.0f)
        {
            end = Quaternion(-end.a, -end.b, -end.c, -end.d);
            dot = -dot;
        }
        dot = std::max(0.0f, std::min(1.0f, dot));

        float weight1; float weight2;
        if (dot > 0.9995f)
        {
            //if close use lerp
            weight1 = 1.0f - t;
            weight2 = t;
        }
        else
        {
            float theta = acosf(dot);
            float sinTheta = sinf(theta);
            
            weight1 = sinf((1.0f - t) * theta) / sinTheta;
            weight2 = sinf(t * theta) / sinTheta;
        }

        Quaternion result(
            weight1 * start.a + weight2 * end.a,
            weight1 * start.b + weight2 * end.b,
            weight1 * start.c + weight2 * end.c,
            weight1 * start.d + weight2 * end.d
        );
        return result.normalize();
    }
    Matrix toMatrix() const
    {
        float aa = a * a, ab = a * b, ac = a * c;
        float bb = b * b, bc = b * c, cc = c * c;
        float da = d * a, db = d * b, dc = d * c;
        Matrix m;
        m[0] = 1 - 2 * (bb + cc);
        m[1] = 2 * (ab - dc);
        m[2] = 2 * (ac + db);
        m[4] = 2 * (ab + dc);
        m[5] = 1 - 2 * (aa + cc);
        m[6] = 2 * (bc - da);
        m[8] = 2 * (ac - db);
        m[9] = 2 * (bc + da);
        m[10] = 1 - 2 * (aa + bb);
        m[3] = m[7] = m[11] = m[12] = m[13] = m[14] = 0;
        m[15] = 1;
        return m;
    }
};

class Colour
{
public:
    struct { float r, g, b, a; };

    Colour()
        :r(0.0f), g(0.0f), b(0.0f), a(1.0f)
    {

    }
    Colour(float r_, float g_, float b_, float a_ = 1.0f)
        :r(r_), g(g_), b(b_), a(a_)
    {

    }
    Colour(unsigned char r_, unsigned char g_, unsigned char b_, unsigned char a_ = 255)
        :r(r_ / 255.0f), g(g_ / 255.0f), b(b_ / 255.0f), a(a_ / 255.0f)
    {

    }

    Colour operator+(const Colour& colour) const
    {
        return Colour(r + colour.r, g + colour.g, b + colour.b, a + colour.a);
    }
    Colour operator*(const Colour& colour) const
    {
        return Colour(r * colour.r, g * colour.g, b * colour.b, a * colour.a);
    }
    Colour operator*(const float val) const
    {
        return Colour(r * val, g * val, b * val, a * val);
    }
    Colour operator/(const float val) const
    {
        return Colour(r / val, g / val, b / val, a / val);
    }
};

class Triangle
{
public:
    union
    {
        Vec4 v[3];
        struct { Vec4 v0, v1, v2; };
    };
    Triangle(const Vec3& a, const Vec3& b, const Vec3& c)
        :v{ Vec4(a),Vec4(b),Vec4(c) }
    {

    }
    Triangle(const Vec4& a, const Vec4& b, const Vec4& c)
        :v{ a,b,c }
    {

    }
    Vec4& operator[] (int index)
    {
        return v[index];
    }

    template<typename t>
    t simpleInterpolateAttribute(t a0, t a1, t a2, float alpha, float beta, float gamma)
    {
        return (a0 * alpha) + (a1 * beta) + (a2 * gamma);
    }

    float edgeFunction(const Vec4& v0, const Vec4& v1, const Vec4& p)
    {
        return (((p.x - v0.x) * (v1.y - v0.y)) - ((v1.x - v0.x) * (p.y - v0.y)));
    }
    void findBounds(const Vec4& v0, const Vec4& v1, const Vec4& v2, Vec4& tr, Vec4& bl, float width, float height)
    {
        tr.x = std::min(std::max(std::max(v0.x, v1.x), v2.x), width - 1.0f);
        tr.y = std::min(std::max(std::max(v0.y, v1.y), v2.y), height - 1.0f);
        bl.x = std::max(std::min(std::min(v0.x, v1.x), v2.x), 0.0f);
        bl.y = std::max(std::min(std::min(v0.y, v1.y), v2.y), 0.0f);
    }
    void drawPrimitiveScreen(int width, int height, GamesEngineeringBase::Window& canvas)
    {
        float projArea = edgeFunction(v[0], v[1], v[2]);
        if (projArea == 0.0f)
            return;

        float area = 1.0f / projArea;

        Vec4 tr;
        Vec4 bl;
        findBounds(v[0], v[1], v[2], tr, bl, static_cast<float>(width), static_cast<float>(height));
        if (bl.x > tr.x || bl.y > tr.y)
            return;

        for (int y = (int)bl.y;y < (int)tr.y + 1;y++)
        {
            for (int x = (int)bl.x;x < (int)tr.x + 1;x++)
            {
                Vec4 p(x + 0.5f, y + 0.5f, 0.0f);
                float alpha = edgeFunction(v[1], v[2], p) * area;
                float beta = edgeFunction(v[2], v[0], p) * area;
                float gamma = edgeFunction(v[0], v[1], p) * area;

                if (alpha >= 0.0f && beta >= 0.0f && gamma >= 0.0f)
                {
                    Colour frag = simpleInterpolateAttribute(Colour(1.0f, 0, 0), Colour(0, 1.0f, 0), Colour(0, 0, 1.0f), alpha, beta, gamma);
                    canvas.draw(x, y,
                        static_cast<unsigned char>(frag.r * 255.0f),
                        static_cast<unsigned char>(frag.g * 255.0f),
                        static_cast<unsigned char>(frag.b * 255.0f));
                }
            }
        }
    }
};