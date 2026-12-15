#pragma once

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>

namespace miniconsole::core::memory {

class FrameAllocator {
  public:
    struct Metrics {
        std::size_t allocationCount{0};
        std::size_t currentUsage{0};
        std::size_t peakUsage{0};
        std::size_t capacity{0};
    };

    FrameAllocator(void *buffer, std::size_t capacity) noexcept
        : m_buffer(static_cast<std::byte *>(buffer)), m_capacity(capacity) {
        assert(m_buffer != nullptr && "Buffer must not be null");
        assert(m_capacity > 0 && "Capacity must be greater than zero");
    }

    FrameAllocator(const FrameAllocator &) = delete;
    FrameAllocator &operator=(const FrameAllocator &) = delete;
    FrameAllocator(FrameAllocator &&) = delete;
    FrameAllocator &operator=(FrameAllocator &&) = delete;

    ~FrameAllocator() = default;

    [[nodiscard]] void *allocate_raw(std::size_t size,
                                     std::size_t alignment = alignof(std::max_align_t)) noexcept {
        assert(std::has_single_bit(alignment) && "Alignment must be a power of 2");

        if (size == 0 || m_offset >= m_capacity) {
            return nullptr;
        }

        void *currentPtr = m_buffer + m_offset;
        std::size_t remainingSpace = m_capacity - m_offset;

        void *alignedPtr = std::align(alignment, size, currentPtr, remainingSpace);
        if (alignedPtr == nullptr) {
            return nullptr;
        }

        const auto *alignedBytePtr = static_cast<std::byte *>(alignedPtr);
        m_offset = static_cast<std::size_t>(alignedBytePtr - m_buffer) + size;

        ++m_allocationCount;
        m_peakUsage = std::max(m_peakUsage, m_offset);

        return alignedPtr;
    }

    template <typename T, typename... Args> [[nodiscard]] T *allocate(Args &&...args) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "FrameAllocator only supports trivially destructible types "
                      "because destructors are not called on reset().");

        void *rawMem = allocate_raw(sizeof(T), alignof(T));
        if (rawMem == nullptr) {
            return nullptr;
        }

        return std::construct_at(static_cast<T *>(rawMem), std::forward<Args>(args)...);
    }

    template <typename T> [[nodiscard]] T *allocate_array(std::size_t count) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "FrameAllocator only supports trivially destructible types.");

        if (count == 0) {
            return nullptr;
        }

        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            return nullptr;
        }

        void *rawMem = allocate_raw(sizeof(T) * count, alignof(T));
        if (rawMem == nullptr) {
            return nullptr;
        }

        auto *typedPtr = static_cast<T *>(rawMem);
        std::uninitialized_value_construct_n(typedPtr, count);
        return typedPtr;
    }

    void reset() noexcept {
        m_offset = 0;
        m_allocationCount = 0;
    }

    [[nodiscard]] Metrics get_metrics() const noexcept {
        return Metrics{
            .allocationCount = m_allocationCount,
            .currentUsage = m_offset,
            .peakUsage = m_peakUsage,
            .capacity = m_capacity,
        };
    }

  private:
    std::byte *m_buffer{nullptr};
    std::size_t m_capacity{0};
    std::size_t m_offset{0};

    std::size_t m_allocationCount{0};
    std::size_t m_peakUsage{0};
};

} // namespace miniconsole::core::memory