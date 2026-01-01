// storage_engine.cpp

// C wrapper that Go calls
extern "C" {
    /**
     * Store file - C wrapper
     * 
     * @param engine: void* pointer to StorageEngine object
     * @param filename: C string "photo.jpg\0"
     * @param data: Pointer to byte array [0xFF, 0xD8, 0xFF, ...]
     * @param size: 10000 (int64_t)
     * @return: C string "file_id\0" or nullptr on error
     */
    const char* store_file_c(void* engine,
                            const char* filename,
                            const char* data,
                            int64_t size) {
        try {
            // Cast void* back to StorageEngine*
            StorageEngine* eng = static_cast<StorageEngine*>(engine);
            
            // Call C++ method
            // Returns: std::string file_id
            std::string file_id = eng->store_file(
                std::string(filename),  // "photo.jpg"
                data,                    // pointer to bytes
                static_cast<size_t>(size) // 10000
            );
            
            // Convert std::string to C string (heap allocated)
            char* result = new char[file_id.length() + 1];
            strcpy(result, file_id.c_str());
            return result;  // Caller must free this!
            
        } catch (const std::exception& e) {
            return nullptr;
        }
    }
}


// storage_engine.cpp

#include <fstream>
#include <sstream>
#include <cstring>
#include <ctime>

// Block size constant
const size_t BLOCK_SIZE = 4096;

class StorageEngine {
private:
    BlockAllocator allocator_;
    std::map<std::string, FileMetadata> metadata_;
    std::string storage_path_;
    std::mutex mutex_;

public:
    /**
     * Store file - C++ implementation
     * 
     * This is where the actual work happens!
     * 
     * @param filename: std::string "photo.jpg"
     * @param data: const char* pointer to 10000 bytes
     * @param size: size_t 10000
     * @return: std::string file_id
     */
    std::string store_file(const std::string& filename,
                          const char* data,
                          size_t size) {
        
        std::lock_guard<std::mutex> lock(mutex_);
        
        // ============================================
        // STEP 1: Calculate blocks needed
        // ============================================
        
        // Formula: ceil(size / BLOCK_SIZE)
        // Implementation: (size + BLOCK_SIZE - 1) / BLOCK_SIZE
        size_t blocks_needed = (size + BLOCK_SIZE - 1) / BLOCK_SIZE;
        
        // Example:
        //   size = 10000
        //   BLOCK_SIZE = 4096
        //   blocks_needed = (10000 + 4096 - 1) / 4096
        //                 = 14095 / 4096
        //                 = 3 (integer division)
        
        std::cout << "Blocks needed: " << blocks_needed << std::endl;
        
        // ============================================
        // STEP 2: Allocate blocks
        // ============================================
        
        // DATA TYPE: std::vector<int64_t>
        // Stores block IDs: [12, 45, 78]
        std::vector<int64_t> allocated_blocks;
        
        for (size_t i = 0; i < blocks_needed; ++i) {
            // Call block allocator to get free block
            int64_t block_id = allocator_.allocate();
            
            if (block_id == -1) {
                // Out of space - cleanup and fail
                for (int64_t bid : allocated_blocks) {
                    allocator_.free(bid);
                }
                throw std::runtime_error("No free blocks");
            }
            
            allocated_blocks.push_back(block_id);
        }
        
        // Now: allocated_blocks = [12, 45, 78]
        std::cout << "Allocated blocks: ";
        for (int64_t bid : allocated_blocks) {
            std::cout << bid << " ";
        }
        std::cout << std::endl;
        
        // ============================================
        // STEP 3: Split file and write to blocks
        // ============================================
        
        size_t bytes_written = 0;
        
        for (size_t i = 0; i < allocated_blocks.size(); ++i) {
            int64_t block_id = allocated_blocks[i];
            
            // How many bytes to write to this block?
            size_t chunk_size = std::min(BLOCK_SIZE, size - bytes_written);
            
            // Example for i=0:
            //   bytes_written = 0
            //   chunk_size = min(4096, 10000 - 0) = 4096
            //
            // Example for i=2:
            //   bytes_written = 8192
            //   chunk_size = min(4096, 10000 - 8192) = 1808
            
            std::cout << "Writing block " << block_id 
                      << ": offset=" << bytes_written
                      << " size=" << chunk_size << std::endl;
            
            // Write chunk to block file
            write_block(block_id, data + bytes_written, chunk_size);
            
            bytes_written += chunk_size;
        }
        
        // ============================================
        // STEP 4: Create and save metadata
        // ============================================
        
        // Generate unique file ID
        std::string file_id = generate_file_id();
        // file_id = "1700161200_123456"
        
        // Create metadata structure
        FileMetadata meta;
        meta.file_id = file_id;
        meta.filename = filename;
        meta.file_size = size;
        meta.blocks = allocated_blocks;
        meta.created_time = time(nullptr);
        
        // Store in map
        metadata_[file_id] = meta;
        
        std::cout << "Metadata saved: file_id=" << file_id << std::endl;
        
        return file_id;
    }
    
    /**
     * Write block to disk
     * 
     * @param block_id: 12 (int64_t)
     * @param data: pointer to chunk data
     * @param size: 4096 or less (last block)
     */
    void write_block(int64_t block_id, const char* data, size_t size) {
        
        // Construct block file path
        std::stringstream path;
        path << storage_path_ << "/block_" << block_id << ".dat";
        // path = "/tmp/storage/block_12.dat"
        
        // Open file in binary mode
        std::ofstream file(path.str(), 
                          std::ios::binary | std::ios::out);
        
        if (!file) {
            throw std::runtime_error("Failed to open block file");
        }
        
        // Write data bytes
        // DATA TYPE: const char* (raw bytes)
        file.write(data, size);
        
        // If size < BLOCK_SIZE, pad with zeros
        if (size < BLOCK_SIZE) {
            std::vector<char> padding(BLOCK_SIZE - size, 0);
            file.write(padding.data(), padding.size());
        }
        
        file.close();
        
        // Now disk contains:
        // /tmp/storage/block_12.dat (4096 bytes)
    }
};


// storage_engine.cpp

/**
 * Retrieve file - C++ implementation
 * 
 * This reads blocks and reassembles the original file!
 * 
 * @param file_id: "1700161200_123456"
 * @param data_out: pointer to receive allocated buffer
 * @param size_out: pointer to receive file size
 * @return: true if successful
 */
bool StorageEngine::retrieve_file(const std::string& file_id,
                                 char** data_out,
                                 size_t* size_out) {
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    // ============================================
    // STEP 1: Look up metadata
    // ============================================
    
    auto it = metadata_.find(file_id);
    if (it == metadata_.end()) {
        return false;  // File not found
    }
    
    const FileMetadata& meta = it->second;
    
    // meta now contains:
    //   meta.file_id = "1700161200_123456"
    //   meta.filename = "photo.jpg"
    //   meta.file_size = 10000
    //   meta.blocks = [12, 45, 78]
    
    std::cout << "Found file: " << meta.filename 
              << " (" << meta.file_size << " bytes)\n";
    std::cout << "Blocks: ";
    for (int64_t bid : meta.blocks) {
        std::cout << bid << " ";
    }
    std::cout << std::endl;
    
    // ============================================
    // STEP 2: Allocate output buffer
    // ============================================
    
    // CRITICAL: Allocate exactly file_size bytes (not BLOCK_SIZE * num_blocks)
    // DATA TYPE: char* (heap allocated array)
    char* buffer = new char[meta.file_size];
    
    // buffer is now a 10000-byte array:
    // buffer[0], buffer[1], ..., buffer[9999]
    
    std::cout << "Allocated buffer: " << meta.file_size << " bytes\n";
    
    // ============================================
    // STEP 3: Read blocks and copy to buffer
    // ============================================
    
    size_t bytes_read = 0;
    
    for (size_t i = 0; i < meta.blocks.size(); ++i) {
        int64_t block_id = meta.blocks[i];
        
        // How many bytes to read from this block?
        size_t chunk_size = std::min(BLOCK_SIZE, meta.file_size - bytes_read);
        
        // Example for i=0:
        //   block_id = 12
        //   bytes_read = 0
        //   chunk_size = min(4096, 10000 - 0) = 4096
        //
        // Example for i=2:
        //   block_id = 78
        //   bytes_read = 8192
        //   chunk_size = min(4096, 10000 - 8192) = 1808  ← Only 1808!
        
        std::cout << "Reading block " << block_id
                  << ": offset=" << bytes_read
                  << " size=" << chunk_size << std::endl;
        
        // Read block into buffer at current offset
        read_block(block_id, buffer + bytes_read, chunk_size);
        
        bytes_read += chunk_size;
    }
    
    // ============================================
    // STEP 4: Return buffer
    // ============================================
    
    *data_out = buffer;    // Return pointer
    *size_out = meta.file_size;  // Return size
    
    std::cout << "File reassembled: " << bytes_read << " bytes\n";
    
    return true;
}

/**
 * Read block from disk
 * 
 * @param block_id: 12
 * @param buffer: pointer to where to copy data
 * @param size: how many bytes to read
 */
void StorageEngine::read_block(int64_t block_id, char* buffer, size_t size) {
    
    // Construct path
    std::stringstream path;
    path << storage_path_ << "/block_" << block_id << ".dat";
    // path = "/tmp/storage/block_12.dat"
    
    // Open file
    std::ifstream file(path.str(), std::ios::binary | std::ios::in);
    
    if (!file) {
        throw std::runtime_error("Failed to open block file");
    }
    
    // Read 'size' bytes into buffer
    // DATA TYPE: char* (raw bytes)
    file.read(buffer, size);
    
    file.close();
    
    // Now buffer contains the data from the block
}
