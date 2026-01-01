#ifndef BLOCK_ALLOCATOR_H
#define BLOCK_ALLOCATOR_H
#include <vector>
#include <mutex>
#include <cstdint>
#include <stdexcept>
/**
* C++ BlockAllocator Class
* 
* This is the core storage engine. It manages:
* - Bitmap: which blocks are free/used
* - Thread safety: mutex protects concurrent access
* - Allocation: finds free blocks
* - Deallocation: marks blocks as free
*/
class BlockAllocator {
private:
std::vector<bool> bitmap_;     
size_t num_blocks_;            
// true = used, false = free
// Total number of blocks
std::mutex mutex_;             
// Thread safet
public:
    /**
     * Constructor: Initialize allocator with N blocks
     * @param num_blocks: Total number of blocks available
     */
    explicit BlockAllocator(size_t num_blocks);
    
    /**
     * Allocate one block
     * @return Block ID (0 to num_blocks-1) or -1 if no free blocks
     */
    int64_t allocate();
    
    /**
     * Free a previously allocated block
     * @param block_id: The block to free
     * @throws std::invalid_argument if block_id out of range
     * @throws std::runtime_error if block already free (double-free)
     */
    void free(int64_t block_id);
    
    /**
     * Check if block is allocated
     * @param block_id: The block to check
     * @return true if allocated, false if free
     */
    bool is_allocated(int64_t block_id) const;
    
    /**
     * Get number of free blocks
     * @return Count of free blocks
     */
    size_t get_free_count() const;
};
/**
 * C Wrapper Functions
 * 
 * These expose C++ class methods as C functions.
 * Go calls these functions via cgo.
 * 
 * Why C wrapper? C++ has "name mangling" which breaks the ABI.
 * C wrapper provides stable C ABI that Go can call.
 */
extern "C" {
    /**
     * Create a new allocator
     * @param num_blocks: Number of blocks
     * @return Opaque pointer to BlockAllocator (cast to void*)
     * 
     * How Go uses it:
     *   allocator := C.create_allocator(1000)
     */
    void* create_allocator(int num_blocks);
    
    /*
         * Destroy allocator and free memory
     * @param allocator: Pointer to BlockAllocator
     * 
     * How Go uses it:
     *   defer C.destroy_allocator(allocator)
     */
    void destroy_allocator(void* allocator);
    
    /**
     * Allocate a block
     * @param allocator: Pointer to BlockAllocator
     * @return Block ID or -1
     * 
     * How Go uses it:
     *   blockID := C.allocate_block(allocator)
     */
    int64_t allocate_block(void* allocator);
    
    /**
     * Free a block
     * @param allocator: Pointer to BlockAllocator
     * @param block_id: Block to free
     * 
     * How Go uses it:
     *   C.free_block(allocator, blockID)
     */
    void free_block(void* allocator, int64_t block_id);
    
    /**
     * Check if block is allocated
     * @param allocator: Pointer to BlockAllocator
     * @param block_id: Block to check
     * @return 1 if allocated, 0 if free
     * 
     * How Go uses it:
     *   isAllocated := C.is_block_allocated(allocator, blockID)
     */
    int is_block_allocated(void* allocator, int64_t block_id);
    
    /**
     * Get free block count
     * @param allocator: Pointer to BlockAllocator
     * @return Number of free blocks
     * 
     * How Go uses it:
     *   freeCount := C.get_free_count(allocator)
     */
    int64_t get_free_count(allocator);
}
#endif // BLOCK_ALLOCATOR_H