#include "engine/core/math.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace engine::core;

static bool nearly_equal(float a, float b, float eps = 1e-5f) {
    return std::fabs(a - b) < eps;
}

void test_vec3() {
    Vec3 a{1.f, 2.f, 3.f};
    Vec3 b{4.f, 5.f, 6.f};
    assert(nearly_equal(a.dot(b), 32.f));
    Vec3 c = a.cross(b);
    assert(nearly_equal(c.x, -3.f));
    assert(nearly_equal(c.y,  6.f));
    assert(nearly_equal(c.z, -3.f));
    assert(nearly_equal(a.normalized().length(), 1.f));
    std::cout << "  Vec3 OK\n";
}

void test_mat4_identity() {
    Mat4 I = Mat4::identity();
    Vec4 v{1.f, 2.f, 3.f, 1.f};
    Vec4 r = I * v;
    assert(nearly_equal(r.x, 1.f) && nearly_equal(r.y, 2.f) && nearly_equal(r.z, 3.f));
    std::cout << "  Mat4 identity OK\n";
}

void test_quat_rotation() {
    Quat q = Quat::from_axis_angle(Vec3{0.f, 1.f, 0.f}, kHalfPi);
    Vec3 v{1.f, 0.f, 0.f};
    Vec3 r = q.rotate(v);
    assert(nearly_equal(r.x, 0.f, 1e-4f));
    assert(nearly_equal(r.y, 0.f, 1e-4f));
    assert(nearly_equal(r.z, -1.f, 1e-4f)); // right-handed
    std::cout << "  Quat rotation OK\n";
}

void test_perspective() {
    Mat4 p = Mat4::perspective(to_radians(60.f), 16.f/9.f, 0.1f, 100.f);
    // Just check it produces finite values and m[11] == -1 (RH [0,1])
    assert(nearly_equal(p.m[11], -1.f));
    std::cout << "  Perspective OK\n";
}

int main() {
    std::cout << "Math tests:\n";
    test_vec3();
    test_mat4_identity();
    test_quat_rotation();
    test_perspective();
    std::cout << "All math tests passed.\n";
    return 0;
}
