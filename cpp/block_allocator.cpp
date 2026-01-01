// block_allocator.cpp
#include "block_allocator.h"
/**
 * Constructor Implementation
 * Initialize bitmap with all blocks free (false)
 */
BlockAllocator::BlockAllocator(size_t num_blocks) 
    : num_blocks_(num_blocks) {
    
    // Create bitmap: false = free, true = used
    bitmap_.resize(num_blocks, false);
}
/**
 * Allocate: Find first free block and mark it used
 */
int64_t BlockAllocator::allocate() {
    // Lock: Prevents race conditions
    // Multiple threads might call allocate() simultaneously
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Linear search for first free block
    for (size_t i = 0; i < num_blocks_; ++i) {
        if (!bitmap_[i]) {  // Found free block
            bitmap_[i] = true;  // Mark as used
            return static_cast<int64_t>(i);  // Return block ID
        }
    }
    
    // No free blocks found
    return -1;
}
/**
 * Free: Mark block as free
 */
void BlockAllocator::free(int64_t block_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Validate block ID
    if (block_id < 0 || block_id >= static_cast<int64_t>(num_blocks_)) {
        throw std::invalid_argument("Block ID out of range");
    }
    
    // Check for double-free (common bug!)
    if (!bitmap_[block_id]) {
        throw std::runtime_error("Block already free (double-free)");
    }
    // Mark as free
    bitmap_[block_id] = false;
}
/**
 * Check if block is allocated
 */
bool BlockAllocator::is_allocated(int64_t block_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (block_id < 0 || block_id >= static_cast<int64_t>(num_blocks_)) {
        return false;
    }
    
    return bitmap_[block_id];
}
/**
 * Get count of free blocks
 */
size_t BlockAllocator::get_free_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    size_t count = 0;
    for (size_t i = 0; i < num_blocks_; ++i) {
        if (!bitmap_[i]) {
            count++;
        }
    }
    
    return count;
}
/**
 * C Wrapper Implementations
 * These convert C function calls to C++ method calls
 */
extern "C" {
    /**
     * Create new allocator
     * 
     * Go Code:
     *   allocator := C.create_allocator(1000)
     * 
     * What happens:
     *   1. new BlockAllocator(1000) creates C++ object
     *   2. Cast to void* to return to Go
     *   3. Go holds this pointer as unsafe.Pointer
     */
    void* create_allocator(int num_blocks) {
        return new BlockAllocator(num_blocks);
    }
    
    /**
     * Destroy allocator (cleanup)
     * 
     *      * 
     * Go Code:
     *   defer C.destroy_allocator(allocator)
     * 
     * What happens:
     *   1. Cast void* back to BlockAllocator*
     *   2. Delete to free memory
     *   3. Prevents memory leak
     */
    void destroy_allocator(void* allocator) {
        delete static_cast<BlockAllocator*>(allocator);
    }
    
    /**
     * Allocate block
     * 
     * Go Code:
     *   blockID := C.allocate_block(allocator)
     * 
     * What happens:
     *   1. Cast allocator back to BlockAllocator*
     *   2. Call C++ allocate() method
     *   3. Return result to Go
     */
    int64_t allocate_block(void* allocator) {
        return static_cast<BlockAllocator*>(allocator)->allocate();
    }
    
    /**
     * Free block
     * 
     * Go Code:
     *   C.free_block(allocator, blockID)
     */
    void free_block(void* allocator, int64_t block_id) {
        try {
            static_cast<BlockAllocator*>(allocator)->free(block_id);
        } catch (const std::exception& e) {
            // In production, log error
            // For now, silently fail (Go should check)
        }
    }
    
    /**
     * Check if allocated
     * 
     * Go Code:
     *   isAllocated := C.is_block_allocated(allocator, blockID)
     *   if isAllocated == 1 { /* block is used */ }
     */
    int is_block_allocated(void* allocator, int64_t block_id) {
        return static_cast<BlockAllocator*>(allocator)->is_allocated(block_id) ?
    }
    
    /**
     * Get free count
     * 
     * Go Code:
     *   freeCount := C.get_free_count(allocator)
     */
    int64_t get_free_count(void* allocator) {
        return static_cast<int64_t>(
            static_cast<BlockAllocator*>(allocator)->get_free_count()
        );
    }
}
