#include <gtest/gtest.h>
#include "block_allocator.h"
/**
* Unit test suite for BlockAllocator
* 
* Testing philosophy:
* - Test one thing at a time
* - Use descriptive test names
* - Test both success and failure cases
*/
// Test fixture: Set up common test environment
class BlockAllocatorTest : public ::testing::Test {
protected:
void SetUp() override {
// Create allocator with 10 blocks for testing
allocator = new BlockAllocator(10);
}
void TearDown() override {
        delete allocator;
    }
    
    BlockAllocator* allocator;
};
// Test 1: Basic allocation works
TEST_F(BlockAllocatorTest, AllocateReturnsValidBlockID) {
    int64_t block_id = allocator->allocate();
    
    // Should return a valid block ID (0-9)
    EXPECT_GE(block_id, 0);
    EXPECT_LT(block_id, 10);
}
// Test 2: Allocated block is marked as used
TEST_F(BlockAllocatorTest, AllocatedBlockIsMarkedUsed) {
    int64_t block_id = allocator->allocate();
    
    EXPECT_TRUE(allocator->is_allocated(block_id));
}
// Test 3: Free count decreases after allocation
TEST_F(BlockAllocatorTest, FreeCountDecreasesAfterAllocation) {
    size_t initial_free = allocator->get_free_count();
    EXPECT_EQ(initial_free, 10);
    
    allocator->allocate();
    
    EXPECT_EQ(allocator->get_free_count(), 9);
}
// Test 4: Can allocate all blocks
TEST_F(BlockAllocatorTest, CanAllocateAllBlocks) {
    for (int i = 0; i < 10; i++) {
        int64_t block_id = allocator->allocate();
        EXPECT_NE(block_id, -1);
    }
    
    EXPECT_EQ(allocator->get_free_count(), 0);
}
// Test 5: Returns -1 when no blocks available
TEST_F(BlockAllocatorTest, ReturnsErrorWhenFull) {
    // Allocate all blocks
    for (int i = 0; i < 10; i++) {
        allocator->allocate();
    }
    
    // Next allocation should fail
    int64_t block_id = allocator->allocate();
    EXPECT_EQ(block_id, -1);
}
// Test 6: Free makes block available again
TEST_F(BlockAllocatorTest, FreeReleasesBlock) {
    int64_t block_id = allocator->allocate();
    allocator->free(block_id);
    
    EXPECT_FALSE(allocator->is_allocated(block_id));
    EXPECT_EQ(allocator->get_free_count(), 10);
}
// Test 7: Can reallocate freed block
TEST_F(BlockAllocatorTest, CanReallocateFreedBlock) {
    int64_t block_id1 = allocator->allocate();
    allocator->free(block_id1);
    
    int64_t block_id2 = allocator->allocate();
    
    // Should reuse the freed block
    EXPECT_EQ(block_id1, block_id2);
}
// Test 8: Double free throws exception
TEST_F(BlockAllocatorTest, DoubleFreeThrowsException) {
    int64_t block_id = allocator->allocate();
    allocator->free(block_id);
    
    // Freeing again should throw
    EXPECT_THROW(allocator->free(block_id), std::runtime_error);
}
// Test 9: Invalid block ID throws exception
TEST_F(BlockAllocatorTest, InvalidBlockIDThrows) {
    EXPECT_THROW(allocator->free(-1), std::invalid_argument);
    EXPECT_THROW(allocator->free(100), std::invalid_argument);
}
// Test 10: Thread safety test
TEST_F(BlockAllocatorTest, ConcurrentAllocationsAreThreadSafe) {
    const int num_threads = 5;
    const int allocations_per_thread = 2;
    
    std::vector<std::thread> threads;
    std::vector<int64_t> allocated_ids;
    std::mutex results_mutex;
    
    // Launch threads that allocate concurrently
    for (int i = 0; i < num_threads; i++) {
        threads.emplace_back([&]() {
            for (int j = 0; j < allocations_per_thread; j++) {
                int64_t id = allocator->allocate();
                
                std::lock_guard<std::mutex> lock(results_mutex);
                allocated_ids.push_back(id);
            }
        });
    }
    
    // Wait for all threads
    for (auto& t : threads) {
t.join();
}
// All allocations should have succeeded
EXPECT_EQ(allocated_ids.size(), num_threads * allocations_per_thread);
// All IDs should be unique (no race condition)
std::sort(allocated_ids.begin(), allocated_ids.end());
auto last = std::unique(allocated_ids.begin(), allocated_ids.end());
EXPECT_EQ(last, allocated_ids.end());
}
// Run all tests
int main(int argc, char** argv) {
testing::InitGoogleTest(&argc, argv);
return RUN_ALL_TESTS();
}