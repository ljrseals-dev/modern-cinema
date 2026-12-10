#include "engine/core/allocator.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>

using namespace engine::core;

void test_linear() {
    LinearAllocator arena(1024);
    void* a = arena.allocate(64, 16);
    void* b = arena.allocate(128, 32);
    assert(a != nullptr && b != nullptr);
    assert(reinterpret_cast<std::uintptr_t>(a) % 16 == 0);
    assert(reinterpret_cast<std::uintptr_t>(b) % 32 == 0);
    assert(arena.used() >= 64 + 128);

    struct alignas(128) OverAligned {
        std::byte value[128];
    };
    auto* over_aligned = static_cast<OverAligned*>(
        arena.allocate(sizeof(OverAligned), alignof(OverAligned)));
    assert(over_aligned != nullptr);
    assert(reinterpret_cast<std::uintptr_t>(over_aligned) % alignof(OverAligned) == 0);

    assert(arena.allocate(1, 0) == nullptr);
    assert(arena.allocate(1, 3) == nullptr);
    assert(arena.allocate(4096, 16) == nullptr);
    arena.reset();
    assert(arena.used() == 0);
    assert(arena.remaining() == arena.capacity());
    std::cout << "  LinearAllocator OK\n";
}

void test_pool() {
    struct Foo { int x; float y; };
    PoolAllocator<Foo, 8> pool;
    Foo* p0 = pool.create(1, 2.f);
    Foo* p1 = pool.create(3, 4.f);
    assert(p0 && p1);
    assert(p0->x == 1 && p1->x == 3);
    pool.destroy(p0);
    pool.deallocate(p0); // duplicate release must not corrupt the free list
    Foo* p2 = pool.create(5, 6.f);
    assert(p2 == p0);
    assert(pool.available() == 6);
    std::cout << "  PoolAllocator OK\n";
}

int main() {
    std::cout << "Allocator tests:\n";
    test_linear();
    test_pool();
    std::cout << "All allocator tests passed.\n";
    return 0;
}
