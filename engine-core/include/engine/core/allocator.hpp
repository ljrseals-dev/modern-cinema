#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>
#include <utility>

namespace engine::core {

// Bump allocator. The backing block is 64-byte aligned; each allocation is
// aligned using its absolute address, so alignments larger than 64 are valid.
class LinearAllocator {
public:
    LinearAllocator() = default;
    explicit LinearAllocator(std::size_t capacity_bytes) { reserve(capacity_bytes); }
    ~LinearAllocator() { release(); }
    LinearAllocator(const LinearAllocator&) = delete;
    LinearAllocator& operator=(const LinearAllocator&) = delete;

    LinearAllocator(LinearAllocator&& other) noexcept { swap(other); }
    LinearAllocator& operator=(LinearAllocator&& other) noexcept {
        if (this != &other) {
            release();
            swap(other);
        }
        return *this;
    }

    void reserve(std::size_t capacity_bytes) {
        std::byte* replacement = nullptr;
        if (capacity_bytes != 0) {
            replacement = static_cast<std::byte*>(
                ::operator new(capacity_bytes, std::align_val_t{base_alignment_}));
        }
        release();
        memory_ = replacement;
        capacity_ = capacity_bytes;
        offset_ = 0;
    }

    [[nodiscard]] void* allocate(
        std::size_t size,
        std::size_t alignment = alignof(std::max_align_t)) noexcept {
        if (memory_ == nullptr || alignment == 0 ||
            (alignment & (alignment - 1)) != 0) {
            return nullptr;
        }

        const auto base = reinterpret_cast<std::uintptr_t>(memory_);
        if (offset_ > capacity_ || base > UINTPTR_MAX - offset_) {
            return nullptr;
        }
        const auto current = base + offset_;
        const auto padding = (alignment - (current & (alignment - 1))) & (alignment - 1);
        if (padding > capacity_ - offset_) {
            return nullptr;
        }
        const auto aligned_offset = offset_ + padding;
        if (size > capacity_ - aligned_offset) {
            return nullptr;
        }

        offset_ = aligned_offset + size;
        return memory_ + aligned_offset;
    }

    template <typename T, typename... Args>
    T* create(Args&&... args) {
        void* memory = allocate(sizeof(T), alignof(T));
        if (memory == nullptr) return nullptr;
        return new (memory) T(std::forward<Args>(args)...);
    }

    void reset() noexcept { offset_ = 0; }
    [[nodiscard]] std::size_t used() const noexcept { return offset_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] std::size_t remaining() const noexcept {
        return offset_ <= capacity_ ? capacity_ - offset_ : 0;
    }

private:
    static constexpr std::size_t base_alignment_ = 64;

    void release() noexcept {
        if (memory_ != nullptr) {
            ::operator delete(memory_, std::align_val_t{base_alignment_});
        }
        memory_ = nullptr;
        capacity_ = 0;
        offset_ = 0;
    }

    void swap(LinearAllocator& other) noexcept {
        std::swap(memory_, other.memory_);
        std::swap(capacity_, other.capacity_);
        std::swap(offset_, other.offset_);
    }

    std::byte* memory_ = nullptr;
    std::size_t capacity_ = 0;
    std::size_t offset_ = 0;
};

template <typename T, std::size_t BlockCount>
class PoolAllocator {
    static_assert(BlockCount > 0, "PoolAllocator requires at least one block");

    union Slot {
        alignas(T) std::byte storage[sizeof(T)];
        std::size_t next;
        Slot() : next(0) {}
    };

public:
    PoolAllocator() noexcept {
        for (std::size_t i = 0; i < BlockCount; ++i) {
            slots_[i].next = (i + 1 < BlockCount) ? i + 1 : npos;
            allocated_[i] = false;
        }
    }

    PoolAllocator(const PoolAllocator&) = delete;
    PoolAllocator& operator=(const PoolAllocator&) = delete;

    [[nodiscard]] T* allocate() noexcept {
        if (free_list_ == npos) return nullptr;
        const auto index = free_list_;
        free_list_ = slots_[index].next;
        allocated_[index] = true;
        return reinterpret_cast<T*>(slots_[index].storage);
    }

    void deallocate(T* pointer) noexcept {
        const auto index = index_of(pointer);
        if (index == npos || !allocated_[index]) return;
        allocated_[index] = false;
        slots_[index].next = free_list_;
        free_list_ = index;
    }

    template <typename... Args>
    T* create(Args&&... args) {
        T* memory = allocate();
        if (memory == nullptr) return nullptr;
        try {
            return new (memory) T(std::forward<Args>(args)...);
        } catch (...) {
            deallocate(memory);
            throw;
        }
    }

    void destroy(T* pointer) {
        const auto index = index_of(pointer);
        if (index == npos || !allocated_[index]) return;
        pointer->~T();
        deallocate(pointer);
    }

    [[nodiscard]] std::size_t available() const noexcept {
        std::size_t count = 0;
        for (bool used : allocated_) {
            if (!used) ++count;
        }
        return count;
    }

private:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    [[nodiscard]] std::size_t index_of(const T* pointer) const noexcept {
        if (pointer == nullptr) return npos;
        const auto address = reinterpret_cast<std::uintptr_t>(pointer);
        const auto begin = reinterpret_cast<std::uintptr_t>(slots_.data());
        const auto bytes = sizeof(Slot) * BlockCount;
        if (address < begin || address - begin >= bytes) return npos;
        const auto offset = static_cast<std::size_t>(address - begin);
        if (offset % sizeof(Slot) != 0) return npos;
        return offset / sizeof(Slot);
    }

    std::array<Slot, BlockCount> slots_{};
    std::array<bool, BlockCount> allocated_{};
    std::size_t free_list_ = 0;
};

class RingAllocator {
public:
    explicit RingAllocator(std::size_t capacity_bytes) : capacity_(capacity_bytes) {
        if (capacity_ != 0) {
            memory_ = static_cast<std::byte*>(
                ::operator new(capacity_, std::align_val_t{base_alignment_}));
        }
    }

    ~RingAllocator() {
        if (memory_ != nullptr) {
            ::operator delete(memory_, std::align_val_t{base_alignment_});
        }
    }

    RingAllocator(const RingAllocator&) = delete;
    RingAllocator& operator=(const RingAllocator&) = delete;

    RingAllocator(RingAllocator&& other) noexcept
        : memory_(other.memory_), capacity_(other.capacity_), head_(other.head_) {
        other.memory_ = nullptr;
        other.capacity_ = 0;
        other.head_ = 0;
    }

    RingAllocator& operator=(RingAllocator&& other) noexcept {
        if (this != &other) {
            if (memory_ != nullptr) {
                ::operator delete(memory_, std::align_val_t{base_alignment_});
            }
            memory_ = other.memory_;
            capacity_ = other.capacity_;
            head_ = other.head_;
            other.memory_ = nullptr;
            other.capacity_ = 0;
            other.head_ = 0;
        }
        return *this;
    }

    [[nodiscard]] void* allocate(
        std::size_t size,
        std::size_t alignment = alignof(std::max_align_t)) noexcept {
        if (memory_ == nullptr || alignment == 0 ||
            (alignment & (alignment - 1)) != 0 || size > capacity_) {
            return nullptr;
        }
        const auto base = reinterpret_cast<std::uintptr_t>(memory_);
        const auto aligned_offset = [base, alignment](std::size_t offset) noexcept {
            if (offset > UINTPTR_MAX - base) return static_cast<std::size_t>(-1);
            const auto address = base + offset;
            const auto padding = (alignment - (address & (alignment - 1))) & (alignment - 1);
            if (padding > UINTPTR_MAX - address) return static_cast<std::size_t>(-1);
            return offset + padding;
        };

        std::size_t start = aligned_offset(head_);
        if (start > capacity_ || size > capacity_ - start) start = aligned_offset(0);
        if (start > capacity_ || size > capacity_ - start) return nullptr;
        head_ = start + size;
        return memory_ + start;
    }

    void reset() noexcept { head_ = 0; }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

private:
    static constexpr std::size_t base_alignment_ = 64;
    std::byte* memory_ = nullptr;
    std::size_t capacity_ = 0;
    std::size_t head_ = 0;
};

} // namespace engine::core
