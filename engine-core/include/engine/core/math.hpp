#pragma once

// ============================================================================
// engine-core – SIMD-friendly math primitives
// Coordinate system : Right-handed (X right, Y up, Z out of screen in view space)
// Projection depth  : [0, 1] (Vulkan / D3D12 / Metal convention)
// ============================================================================

#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <limits>

namespace engine::core {

// ---------------------------------------------------------------------------
// Scalar helpers
// ---------------------------------------------------------------------------
constexpr float kPi        = 3.14159265358979323846f;
constexpr float kTwoPi     = 6.28318530717958647692f;
constexpr float kHalfPi    = 1.57079632679489661923f;
constexpr float kDegToRad  = kPi / 180.0f;
constexpr float kRadToDeg  = 180.0f / kPi;
constexpr float kEpsilon   = 1e-6f;

inline constexpr float to_radians(float degrees) noexcept { return degrees * kDegToRad; }
inline constexpr float to_degrees(float radians) noexcept { return radians * kRadToDeg; }

inline float clamp(float v, float lo, float hi) noexcept {
    return std::max(lo, std::min(v, hi));
}

// ---------------------------------------------------------------------------
// Vec2
// ---------------------------------------------------------------------------
struct Vec2 {
    float x = 0.f, y = 0.f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(const Vec2& o) const noexcept { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const noexcept { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const noexcept { return {x * s, y * s}; }
    constexpr Vec2 operator/(float s) const noexcept { return {x / s, y / s}; }
    constexpr Vec2& operator+=(const Vec2& o) noexcept { x += o.x; y += o.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& o) noexcept { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2& operator*=(float s) noexcept { x *= s; y *= s; return *this; }

    [[nodiscard]] constexpr float length_sq() const noexcept { return x * x + y * y; }
    [[nodiscard]] float length() const noexcept { return std::sqrt(length_sq()); }
    [[nodiscard]] Vec2 normalized() const noexcept {
        float len = length();
        return len > kEpsilon ? (*this) / len : Vec2{};
    }
    [[nodiscard]] constexpr float dot(const Vec2& o) const noexcept { return x * o.x + y * o.y; }
};

// ---------------------------------------------------------------------------
// Vec3
// ---------------------------------------------------------------------------
struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    explicit constexpr Vec3(float s) : x(s), y(s), z(s) {}

    constexpr Vec3 operator+(const Vec3& o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const noexcept { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(float s) const noexcept { return {x / s, y / s, z / s}; }
    constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }
    constexpr Vec3& operator+=(const Vec3& o) noexcept { x += o.x; y += o.y; z += o.z; return *this; }
    constexpr Vec3& operator-=(const Vec3& o) noexcept { x -= o.x; y -= o.y; z -= o.z; return *this; }
    constexpr Vec3& operator*=(float s) noexcept { x *= s; y *= s; z *= s; return *this; }

    [[nodiscard]] constexpr float length_sq() const noexcept { return x * x + y * y + z * z; }
    [[nodiscard]] float length() const noexcept { return std::sqrt(length_sq()); }
    [[nodiscard]] Vec3 normalized() const noexcept {
        float len = length();
        return len > kEpsilon ? (*this) / len : Vec3{};
    }
    [[nodiscard]] constexpr float dot(const Vec3& o) const noexcept { return x * o.x + y * o.y + z * o.z; }
    [[nodiscard]] constexpr Vec3 cross(const Vec3& o) const noexcept {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
};

inline constexpr Vec3 operator*(float s, const Vec3& v) noexcept { return v * s; }

// ---------------------------------------------------------------------------
// Vec4
// ---------------------------------------------------------------------------
struct Vec4 {
    float x = 0.f, y = 0.f, z = 0.f, w = 0.f;

    constexpr Vec4() = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}

    constexpr Vec4 operator+(const Vec4& o) const noexcept { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    constexpr Vec4 operator-(const Vec4& o) const noexcept { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    constexpr Vec4 operator*(float s) const noexcept { return {x * s, y * s, z * s, w * s}; }
    constexpr Vec4 operator/(float s) const noexcept { return {x / s, y / s, z / s, w / s}; }

    [[nodiscard]] constexpr float length_sq() const noexcept { return x * x + y * y + z * z + w * w; }
    [[nodiscard]] float length() const noexcept { return std::sqrt(length_sq()); }
    [[nodiscard]] constexpr float dot(const Vec4& o) const noexcept {
        return x * o.x + y * o.y + z * o.z + w * o.w;
    }
    [[nodiscard]] constexpr Vec3 xyz() const noexcept { return {x, y, z}; }
};

// ---------------------------------------------------------------------------
// Mat4 – column-major, right-handed
// ---------------------------------------------------------------------------
struct Mat4 {
    // columns
    float m[16] = {
        1,0,0,0,
        0,1,0,0,
        0,0,1,0,
        0,0,0,1
    };

    constexpr Mat4() = default;

    static constexpr Mat4 identity() noexcept { return Mat4{}; }

    static Mat4 translation(const Vec3& t) noexcept {
        Mat4 r;
        r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
        return r;
    }

    static Mat4 scale(const Vec3& s) noexcept {
        Mat4 r;
        r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
        return r;
    }

    static Mat4 rotation_x(float radians) noexcept {
        Mat4 r;
        float c = std::cos(radians), s = std::sin(radians);
        r.m[5] = c;  r.m[6] = s;
        r.m[9] = -s; r.m[10] = c;
        return r;
    }

    static Mat4 rotation_y(float radians) noexcept {
        Mat4 r;
        float c = std::cos(radians), s = std::sin(radians);
        r.m[0] = c;  r.m[2] = -s;
        r.m[8] = s;  r.m[10] = c;
        return r;
    }

    static Mat4 rotation_z(float radians) noexcept {
        Mat4 r;
        float c = std::cos(radians), s = std::sin(radians);
        r.m[0] = c;  r.m[1] = s;
        r.m[4] = -s; r.m[5] = c;
        return r;
    }

    // Right-handed look-at (eye → target, up)
    static Mat4 look_at(const Vec3& eye, const Vec3& target, const Vec3& up) noexcept {
        Vec3 f = (target - eye).normalized();
        Vec3 s = f.cross(up).normalized();
        Vec3 u = s.cross(f);

        Mat4 r;
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
        r.m[12] = -s.dot(eye);
        r.m[13] = -u.dot(eye);
        r.m[14] =  f.dot(eye);
        return r;
    }

    // Perspective, depth range [0, 1], right-handed, Vulkan-style (Y flipped for clip space if needed)
    static Mat4 perspective(float fovy_radians, float aspect, float z_near, float z_far) noexcept {
        float tan_half = std::tan(fovy_radians * 0.5f);
        Mat4 r{};
        std::memset(r.m, 0, sizeof(r.m));
        r.m[0]  = 1.0f / (aspect * tan_half);
        r.m[5]  = 1.0f / tan_half;
        r.m[10] = z_far / (z_near - z_far);          // [0,1] mapping
        r.m[11] = -1.0f;
        r.m[14] = (z_far * z_near) / (z_near - z_far);
        return r;
    }

    Mat4 operator*(const Mat4& o) const noexcept {
        Mat4 r{};
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                r.m[col * 4 + row] =
                    m[0 * 4 + row] * o.m[col * 4 + 0] +
                    m[1 * 4 + row] * o.m[col * 4 + 1] +
                    m[2 * 4 + row] * o.m[col * 4 + 2] +
                    m[3 * 4 + row] * o.m[col * 4 + 3];
            }
        }
        return r;
    }

    Vec4 operator*(const Vec4& v) const noexcept {
        return {
            m[0]*v.x + m[4]*v.y + m[8]*v.z  + m[12]*v.w,
            m[1]*v.x + m[5]*v.y + m[9]*v.z  + m[13]*v.w,
            m[2]*v.x + m[6]*v.y + m[10]*v.z + m[14]*v.w,
            m[3]*v.x + m[7]*v.y + m[11]*v.z + m[15]*v.w
        };
    }

    [[nodiscard]] const float* data() const noexcept { return m; }
    float* data() noexcept { return m; }
};

// ---------------------------------------------------------------------------
// Quat – unit quaternion, Hamilton convention
// ---------------------------------------------------------------------------
struct Quat {
    float x = 0.f, y = 0.f, z = 0.f, w = 1.f;

    constexpr Quat() = default;
    constexpr Quat(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}

    static Quat from_axis_angle(const Vec3& axis, float radians) noexcept {
        float half = radians * 0.5f;
        float s = std::sin(half);
        Vec3 n = axis.normalized();
        return {n.x * s, n.y * s, n.z * s, std::cos(half)};
    }

    static Quat identity() noexcept { return {}; }

    Quat operator*(const Quat& o) const noexcept {
        return {
            w*o.x + x*o.w + y*o.z - z*o.y,
            w*o.y - x*o.z + y*o.w + z*o.x,
            w*o.z + x*o.y - y*o.x + z*o.w,
            w*o.w - x*o.x - y*o.y - z*o.z
        };
    }

    [[nodiscard]] Quat conjugated() const noexcept { return {-x, -y, -z, w}; }
    [[nodiscard]] float length_sq() const noexcept { return x*x + y*y + z*z + w*w; }
    [[nodiscard]] Quat normalized() const noexcept {
        float len = std::sqrt(length_sq());
        if (len < kEpsilon) return identity();
        float inv = 1.0f / len;
        return {x*inv, y*inv, z*inv, w*inv};
    }

    [[nodiscard]] Mat4 to_mat4() const noexcept {
        float xx = x*x, yy = y*y, zz = z*z;
        float xy = x*y, xz = x*z, yz = y*z;
        float wx = w*x, wy = w*y, wz = w*z;

        Mat4 r;
        r.m[0] = 1.f - 2.f*(yy + zz);
        r.m[1] = 2.f*(xy + wz);
        r.m[2] = 2.f*(xz - wy);
        r.m[3] = 0.f;

        r.m[4] = 2.f*(xy - wz);
        r.m[5] = 1.f - 2.f*(xx + zz);
        r.m[6] = 2.f*(yz + wx);
        r.m[7] = 0.f;

        r.m[8]  = 2.f*(xz + wy);
        r.m[9]  = 2.f*(yz - wx);
        r.m[10] = 1.f - 2.f*(xx + yy);
        r.m[11] = 0.f;

        r.m[12] = r.m[13] = r.m[14] = 0.f;
        r.m[15] = 1.f;
        return r;
    }

    [[nodiscard]] Vec3 rotate(const Vec3& v) const noexcept {
        // q * (v,0) * q^-1
        Quat qv{v.x, v.y, v.z, 0.f};
        Quat r = (*this) * qv * conjugated();
        return {r.x, r.y, r.z};
    }
};

// ---------------------------------------------------------------------------
// AABB
// ---------------------------------------------------------------------------
struct AABB {
    Vec3 min{ std::numeric_limits<float>::max() };
    Vec3 max{ std::numeric_limits<float>::lowest() };

    void expand(const Vec3& p) noexcept {
        min.x = std::min(min.x, p.x); min.y = std::min(min.y, p.y); min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x); max.y = std::max(max.y, p.y); max.z = std::max(max.z, p.z);
    }

    [[nodiscard]] Vec3 center() const noexcept { return (min + max) * 0.5f; }
    [[nodiscard]] Vec3 extents() const noexcept { return (max - min) * 0.5f; }
    [[nodiscard]] bool valid() const noexcept {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }
};

// ---------------------------------------------------------------------------
// Ray
// ---------------------------------------------------------------------------
struct Ray {
    Vec3 origin;
    Vec3 direction; // should be normalized

    [[nodiscard]] Vec3 point_at(float t) const noexcept { return origin + direction * t; }
};

// ---------------------------------------------------------------------------
// Frustum (6 planes, xyz = normal, w = distance)
// ---------------------------------------------------------------------------
struct Frustum {
    Vec4 planes[6]; // left, right, bottom, top, near, far

    // Extract from view-projection matrix (column-major, [0,1] depth)
    static Frustum from_matrix(const Mat4& vp) noexcept {
        Frustum f;
        // Left
        f.planes[0] = {vp.m[3] + vp.m[0], vp.m[7] + vp.m[4], vp.m[11] + vp.m[8],  vp.m[15] + vp.m[12]};
        // Right
        f.planes[1] = {vp.m[3] - vp.m[0], vp.m[7] - vp.m[4], vp.m[11] - vp.m[8],  vp.m[15] - vp.m[12]};
        // Bottom
        f.planes[2] = {vp.m[3] + vp.m[1], vp.m[7] + vp.m[5], vp.m[11] + vp.m[9],  vp.m[15] + vp.m[13]};
        // Top
        f.planes[3] = {vp.m[3] - vp.m[1], vp.m[7] - vp.m[5], vp.m[11] - vp.m[9],  vp.m[15] - vp.m[13]};
        // Near
        f.planes[4] = {vp.m[3] + vp.m[2], vp.m[7] + vp.m[6], vp.m[11] + vp.m[10], vp.m[15] + vp.m[14]};
        // Far
        f.planes[5] = {vp.m[3] - vp.m[2], vp.m[7] - vp.m[6], vp.m[11] - vp.m[10], vp.m[15] - vp.m[14]};

        for (auto& p : f.planes) {
            float len = std::sqrt(p.x*p.x + p.y*p.y + p.z*p.z);
            if (len > kEpsilon) {
                p.x /= len; p.y /= len; p.z /= len; p.w /= len;
            }
        }
        return f;
    }

    [[nodiscard]] bool intersects(const AABB& box) const noexcept {
        for (const auto& plane : planes) {
            Vec3 positive{
                plane.x > 0.f ? box.max.x : box.min.x,
                plane.y > 0.f ? box.max.y : box.min.y,
                plane.z > 0.f ? box.max.z : box.min.z
            };
            if (plane.x * positive.x + plane.y * positive.y + plane.z * positive.z + plane.w < 0.f)
                return false;
        }
        return true;
    }
};

} // namespace engine::core
