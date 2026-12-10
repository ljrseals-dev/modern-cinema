#include "engine/ecs/registry.hpp"
#include "engine/ecs/transform.hpp"
#include <cassert>
#include <iostream>

using namespace engine::ecs;
using namespace engine::core;

void test_create_destroy() {
    Registry reg;
    Entity e0 = reg.create();
    Entity e1 = reg.create();
    assert(reg.valid(e0) && reg.valid(e1));
    assert(e0 != e1);
    reg.destroy(e0);
    assert(!reg.valid(e0));
    Entity e2 = reg.create(); // should recycle index
    assert(reg.valid(e2));
    assert(e2.index() == e0.index());
    assert(e2.generation() != e0.generation());
    std::cout << "  Create/Destroy OK\n";
}

void test_components() {
    Registry reg;
    Entity e = reg.create();
    reg.emplace<LocalTransform>(e, LocalTransform{});
    assert(reg.has<LocalTransform>(e));
    auto& t = reg.get<LocalTransform>(e);
    t.position = {1.f, 2.f, 3.f};
    assert(reg.get<LocalTransform>(e).position.x == 1.f);
    reg.remove<LocalTransform>(e);
    assert(!reg.has<LocalTransform>(e));
    std::cout << "  Components OK\n";
}

void test_each() {
    Registry reg;
    for (int i = 0; i < 10; ++i) {
        Entity e = reg.create();
        LocalTransform lt;
        lt.position.x = static_cast<float>(i);
        reg.emplace<LocalTransform>(e, lt);
    }
    int count = 0;
    reg.each<LocalTransform>([&](Entity, LocalTransform& t) {
        (void)t;
        ++count;
    });
    assert(count == 10);
    std::cout << "  each() OK\n";
}

void test_transform_propagation() {
    Registry reg;
    Entity root = reg.create();
    Entity child = reg.create();

    LocalTransform root_lt;
    root_lt.position = {10.f, 0.f, 0.f};
    reg.emplace<LocalTransform>(root, root_lt);

    LocalTransform child_lt;
    child_lt.position = {5.f, 0.f, 0.f};
    reg.emplace<LocalTransform>(child, child_lt);

    Hierarchy h;
    h.parent = root;
    reg.emplace<Hierarchy>(child, h);

    Hierarchy rh;
    rh.first_child = child;
    reg.emplace<Hierarchy>(root, rh);

    propagate_transforms(reg);

    assert(reg.has<WorldTransform>(root));
    assert(reg.has<WorldTransform>(child));
    // Child world X should be ~15
    float wx = reg.get<WorldTransform>(child).matrix.m[12];
    assert(wx > 14.f && wx < 16.f);
    std::cout << "  Transform propagation OK\n";
}

int main() {
    std::cout << "ECS tests:\n";
    test_create_destroy();
    test_components();
    test_each();
    test_transform_propagation();
    std::cout << "All ECS tests passed.\n";
    return 0;
}
