#include "core/memory/fixed_block_allocator.hpp"
#include <gtest/gtest.h>

using namespace miniconsole::core::memory;

TEST(FixedBlockAllocatorTest, BasicAllocationAndDeallocation) {
    constexpr int kBlockSize = 32;
    constexpr int kBlockCount = 10;
    FixedBlockAllocator allocator(FixedBlockAllocator::BlockSize{kBlockSize},
                                  FixedBlockAllocator::BlockCount{kBlockCount});

    EXPECT_EQ(allocator.get_active_allocation_count(), 0);

    void *block_one = allocator.allocate();
    void *block_two = allocator.allocate();

    EXPECT_NE(block_one, nullptr);
    EXPECT_NE(block_two, nullptr);
    EXPECT_NE(block_one, block_two);
    EXPECT_EQ(allocator.get_active_allocation_count(), 2);
    EXPECT_EQ(allocator.get_total_allocation_count(), 2);

    allocator.deallocate(block_one);
    EXPECT_EQ(allocator.get_active_allocation_count(), 1);

    allocator.deallocate(block_two);
    EXPECT_EQ(allocator.get_active_allocation_count(), 0);
}

TEST(FixedBlockAllocatorTest, PoolExhaustion) {
    constexpr int kBlockSize = 16;
    constexpr int kBlockCount = 2;
    FixedBlockAllocator allocator(FixedBlockAllocator::BlockSize{kBlockSize},
                                  FixedBlockAllocator::BlockCount{kBlockCount});

    void *block_one = allocator.allocate();
    void *block_two = allocator.allocate();
    void *block_three = allocator.allocate();

    EXPECT_NE(block_one, nullptr);
    EXPECT_NE(block_two, nullptr);
    EXPECT_EQ(block_three, nullptr);

    allocator.deallocate(block_one);
    void *block_four = allocator.allocate();
    EXPECT_NE(block_four, nullptr);
}