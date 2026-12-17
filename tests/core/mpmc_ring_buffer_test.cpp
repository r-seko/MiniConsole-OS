#include "core/container/mpmc_ring_buffer.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <thread>
#include <vector>

namespace miniconsole::core::container::test {

namespace {

constexpr std::size_t kSmallCapacity = 4U;
constexpr std::size_t kStressCapacity = 64U;
constexpr std::size_t kNumProducers = 4U;
constexpr std::size_t kNumConsumers = 4U;
constexpr std::size_t kItemsPerProducer = 25000U;
constexpr std::size_t kTotalItems = kNumProducers * kItemsPerProducer;

} // namespace

TEST(MpmCRingBufferTest, SingleThreadBasicPushPop) {
    MpmCRingBuffer<std::uint32_t, kSmallCapacity> queue;
    std::uint32_t value = 0U;

    EXPECT_FALSE(queue.try_pop(value));

    for (std::uint32_t i = 1U; i <= static_cast<std::uint32_t>(kSmallCapacity); ++i) {
        EXPECT_TRUE(queue.try_push(i));
    }

    constexpr std::uint32_t kOverflowValue = 99U;
    EXPECT_FALSE(queue.try_push(kOverflowValue));

    for (std::uint32_t i = 1U; i <= static_cast<std::uint32_t>(kSmallCapacity); ++i) {
        EXPECT_TRUE(queue.try_pop(value));
        EXPECT_EQ(value, i);
    }

    EXPECT_FALSE(queue.try_pop(value));
}

TEST(MpmCRingBufferTest, MultiProducerMultiConsumerNoLossNoDuplicate) {
    MpmCRingBuffer<std::size_t, kStressCapacity> queue;

    std::atomic<std::size_t> producedCount{0U};
    std::atomic<std::size_t> consumedCount{0U};
    std::atomic<bool> producersDone{false};

    std::vector<std::atomic<std::uint32_t>> seen(kTotalItems);
    for (auto &flag : seen) {
        flag.store(0U, std::memory_order_relaxed);
    }

    std::vector<std::thread> producers;
    producers.reserve(kNumProducers);
    for (std::size_t p = 0U; p < kNumProducers; ++p) {
        producers.emplace_back([&, p]() {
            const std::size_t start = p * kItemsPerProducer;
            const std::size_t end = start + kItemsPerProducer;
            for (std::size_t item = start; item < end; ++item) {
                while (!queue.try_push(item)) {
                    std::this_thread::yield();
                }
                producedCount.fetch_add(1U, std::memory_order_relaxed);
            }
        });
    }

    std::vector<std::thread> consumers;
    consumers.reserve(kNumConsumers);
    for (std::size_t c = 0U; c < kNumConsumers; ++c) {
        consumers.emplace_back([&]() {
            std::size_t item = 0U;
            while (true) {
                if (queue.try_pop(item)) {
                    ASSERT_LT(item, kTotalItems);
                    seen[item].fetch_add(1U, std::memory_order_relaxed);
                    consumedCount.fetch_add(1U, std::memory_order_relaxed);
                } else if (producersDone.load(std::memory_order_acquire) &&
                           consumedCount.load(std::memory_order_relaxed) == kTotalItems) {
                    break;
                } else {
                    std::this_thread::yield();
                }
            }
        });
    }

    for (auto &producer : producers) {
        producer.join();
    }
    producersDone.store(true, std::memory_order_release);

    for (auto &consumer : consumers) {
        consumer.join();
    }

    EXPECT_EQ(producedCount.load(std::memory_order_relaxed), kTotalItems);
    EXPECT_EQ(consumedCount.load(std::memory_order_relaxed), kTotalItems);

    for (std::size_t i = 0U; i < kTotalItems; ++i) {
        EXPECT_EQ(seen[i].load(std::memory_order_relaxed), 1U)
            << "Item " << i << " was not consumed exactly once.";
    }
}

} // namespace miniconsole::core::container::test