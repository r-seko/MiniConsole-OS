#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace miniconsole::core::container {

namespace detail {
constexpr std::size_t kCacheLineSize = 64U;
}

template <typename T, std::size_t Capacity> class MpmCRingBuffer {
    static_assert(Capacity >= 2U, "Capacity must be at least 2.");
    static_assert(std::has_single_bit(Capacity), "Capacity must be a power of 2.");
    static_assert(std::is_default_constructible_v<T>, "T must be default constructible.");
    static_assert(std::is_nothrow_move_assignable_v<T> || std::is_trivially_copyable_v<T>,
                  "T should be nothrow move assignable or trivially copyable.");

  public:
    MpmCRingBuffer() noexcept {
        for (std::size_t i = 0U; i < Capacity; ++i) {
            m_cells[i].sequence.store(i, std::memory_order_relaxed);
        }
    }

    MpmCRingBuffer(const MpmCRingBuffer &) = delete;
    MpmCRingBuffer &operator=(const MpmCRingBuffer &) = delete;
    MpmCRingBuffer(MpmCRingBuffer &&) = delete;
    MpmCRingBuffer &operator=(MpmCRingBuffer &&) = delete;

    ~MpmCRingBuffer() = default;

    [[nodiscard]] bool try_push(T value) noexcept {
        std::size_t pos = m_head.load(std::memory_order_relaxed);

        while (true) {
            Cell &cell = m_cells[pos & kMask];
            const std::size_t seq = cell.sequence.load(std::memory_order_acquire);
            const auto diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos);

            if (diff == 0) {
                if (m_head.compare_exchange_weak(pos, pos + 1U, std::memory_order_relaxed)) {
                    cell.data = std::move(value);
                    cell.sequence.store(pos + 1U, std::memory_order_release);
                    return true;
                }
            } else if (diff < 0) {
                return false;
            } else {
                pos = m_head.load(std::memory_order_relaxed);
            }
        }
    }

    [[nodiscard]] bool try_pop(T &outValue) noexcept {
        std::size_t pos = m_tail.load(std::memory_order_relaxed);

        while (true) {
            Cell &cell = m_cells[pos & kMask];
            const std::size_t seq = cell.sequence.load(std::memory_order_acquire);
            const auto diff =
                static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos + 1U);

            if (diff == 0) {
                if (m_tail.compare_exchange_weak(pos, pos + 1U, std::memory_order_relaxed)) {
                    outValue = std::move(cell.data);
                    cell.sequence.store(pos + Capacity, std::memory_order_release);
                    return true;
                }
            } else if (diff < 0) {
                return false;
            } else {
                pos = m_tail.load(std::memory_order_relaxed);
            }
        }
    }

    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return Capacity; }

  private:
    struct alignas(detail::kCacheLineSize) Cell {
        std::atomic<std::size_t> sequence{0U};
        T data{};
    };

    static constexpr std::size_t kMask = Capacity - 1U;

    alignas(detail::kCacheLineSize) std::array<Cell, Capacity> m_cells{};
    alignas(detail::kCacheLineSize) std::atomic<std::size_t> m_head{0U};
    alignas(detail::kCacheLineSize) std::atomic<std::size_t> m_tail{0U};
};

} // namespace miniconsole::core::container