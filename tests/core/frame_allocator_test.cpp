#include "core/memory/frame_allocator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>

namespace miniconsole::core::memory::test {

namespace {

constexpr std::size_t kCacheLineSize = 64U;
constexpr std::size_t kDefaultAlignment = 16U;
constexpr std::size_t kSmallBufferSize = 64U;
constexpr std::size_t kMediumBufferSize = 256U;
constexpr std::size_t kLargeBufferSize = 512U;
constexpr std::size_t kExtraLargeBufferSize = 1024U;

struct TestPayload {
    std::uint64_t id{0};
    float value{0.0F};
};

struct alignas(kCacheLineSize) CacheAlignedData {
    std::array<std::uint8_t, kCacheLineSize> bytes{};
};

} // namespace

TEST(FrameAllocatorTest, BasicRawAllocation) {
    constexpr std::size_t kAllocSize1 = 16U;
    constexpr std::size_t kAllocSize2 = 32U;
    constexpr std::size_t kAlign8 = 8U;
    constexpr std::size_t kExpectedMinUsage = kAllocSize1 + kAllocSize2;

    alignas(kDefaultAlignment) std::array<std::byte, kMediumBufferSize> buffer{};
    FrameAllocator allocator(buffer.data(), buffer.size());

    void *ptr1 = allocator.allocate_raw(kAllocSize1, kAlign8);
    ASSERT_NE(ptr1, nullptr);

    void *ptr2 = allocator.allocate_raw(kAllocSize2, kAlign8);
    ASSERT_NE(ptr2, nullptr);
    EXPECT_NE(ptr1, ptr2);

    const auto metrics = allocator.get_metrics();
    EXPECT_EQ(metrics.allocationCount, 2U);
    EXPECT_GE(metrics.currentUsage, kExpectedMinUsage);
    EXPECT_EQ(metrics.peakUsage, metrics.currentUsage);
    EXPECT_EQ(metrics.capacity, kMediumBufferSize);
}

TEST(FrameAllocatorTest, StrictAlignmentGuarantee) {
    constexpr std::size_t kUnalignedSize = 1U;
    constexpr std::size_t kUnalignedAlign = 1U;
    constexpr std::size_t kPayloadSize = 32U;

    alignas(kCacheLineSize) std::array<std::byte, kLargeBufferSize> buffer{};
    FrameAllocator allocator(buffer.data(), buffer.size());

    void *unalignedStart = allocator.allocate_raw(kUnalignedSize, kUnalignedAlign);
    ASSERT_NE(unalignedStart, nullptr);

    void *alignedPtr = allocator.allocate_raw(kPayloadSize, kCacheLineSize);
    ASSERT_NE(alignedPtr, nullptr);

    const auto address = reinterpret_cast<std::uintptr_t>(alignedPtr);
    EXPECT_EQ(address % kCacheLineSize, 0U);
}

TEST(FrameAllocatorTest, TypedObjectAndArrayAllocation) {
    constexpr std::uint64_t kSampleId = 42U;
    constexpr float kSampleValue = 3.14F;
    constexpr std::size_t kArrayCount = 10U;
    constexpr std::uint32_t kMultiplier = 10U;

    alignas(kCacheLineSize) std::array<std::byte, kExtraLargeBufferSize> buffer{};
    FrameAllocator allocator(buffer.data(), buffer.size());

    auto *payload =
        allocator.allocate<TestPayload>(TestPayload{.id = kSampleId, .value = kSampleValue});
    ASSERT_NE(payload, nullptr);
    EXPECT_EQ(payload->id, kSampleId);
    EXPECT_FLOAT_EQ(payload->value, kSampleValue);

    auto *alignedObj = allocator.allocate<CacheAlignedData>();
    ASSERT_NE(alignedObj, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(alignedObj) % kCacheLineSize, 0U);

    auto *intArray = allocator.allocate_array<std::uint32_t>(kArrayCount);
    ASSERT_NE(intArray, nullptr);
    for (std::size_t i = 0; i < kArrayCount; ++i) {
        EXPECT_EQ(intArray[i], 0U);
        intArray[i] = static_cast<std::uint32_t>(i) * kMultiplier;
    }
    EXPECT_EQ(intArray[kArrayCount - 1U], (kArrayCount - 1U) * kMultiplier);
}

TEST(FrameAllocatorTest, OutOfMemoryReturnsNullptr) {
    constexpr std::size_t kOverflowSize = 1U;
    constexpr std::size_t kMinAlign = 1U;
    constexpr std::size_t kAlign8 = 8U;

    alignas(kDefaultAlignment) std::array<std::byte, kSmallBufferSize> buffer{};
    FrameAllocator allocator(buffer.data(), buffer.size());

    void *ptr1 = allocator.allocate_raw(kSmallBufferSize, kDefaultAlignment);
    ASSERT_NE(ptr1, nullptr);

    void *ptr2 = allocator.allocate_raw(kOverflowSize, kMinAlign);
    EXPECT_EQ(ptr2, nullptr);

    EXPECT_EQ(allocator.allocate_raw(0U, kAlign8), nullptr);
    EXPECT_EQ(allocator.allocate_array<int>(0U), nullptr);
}

TEST(FrameAllocatorTest, ResetClearsUsageButPreservesPeak) {
    constexpr std::size_t kFrame1AllocSize = 128U;
    constexpr std::size_t kFrame2AllocSize = 32U;

    alignas(kDefaultAlignment) std::array<std::byte, kMediumBufferSize> buffer{};
    FrameAllocator allocator(buffer.data(), buffer.size());

    ASSERT_NE(allocator.allocate_raw(kFrame1AllocSize, kDefaultAlignment), nullptr);
    EXPECT_EQ(allocator.get_metrics().currentUsage, kFrame1AllocSize);
    EXPECT_EQ(allocator.get_metrics().peakUsage, kFrame1AllocSize);

    allocator.reset();
    EXPECT_EQ(allocator.get_metrics().currentUsage, 0U);
    EXPECT_EQ(allocator.get_metrics().allocationCount, 0U);
    EXPECT_EQ(allocator.get_metrics().peakUsage, kFrame1AllocSize);

    ASSERT_NE(allocator.allocate_raw(kFrame2AllocSize, kDefaultAlignment), nullptr);
    EXPECT_EQ(allocator.get_metrics().currentUsage, kFrame2AllocSize);
    EXPECT_EQ(allocator.get_metrics().peakUsage, kFrame1AllocSize);
}

} // namespace miniconsole::core::memory::test