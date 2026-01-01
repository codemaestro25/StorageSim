package main

/*
#include "block_allocator.h"
#cgo LDFLAGS: -L. -lblock_allocator -lstdc++
*/
import "C"
import (
	"encoding/json"
	"fmt"
	"log"
	"net/http"
	"strconv"
	"unsafe"
)

/**
 * cgo Header Explanation
 *
 * #include "block_allocator.h"
 *   - Tells Go to include C++ header file
 *   - Now Go can see C wrapper functions
 *
 * #cgo LDFLAGS: -L. -lblock_allocator -lstdc++
 *   - -L. : Look for libraries in current directory
 *   - -lblock_allocator : Link against libblock_allocator.so
 *   - -lstdc++ : Link C++ standard library
 */
// Global allocator (created once on startup)
var allocator unsafe.Pointer

/**
 * Response structures (marshalled to JSON)
 */
type AllocateResponse struct {
	BlockID int64  `json:"block_id"`
	Message string `json:"message"`
}
type FreeResponse struct {
	BlockID int64  `json:"block_id"`
	Message string `json:"message"`
}
type StatusResponse struct {
	BlockID     int64 `json:"block_id"`
	IsAllocated bool  `json:"is_allocated"`
}
type StatsResponse struct {
	TotalBlocks     int64 `json:"total_blocks"`
	FreeBlocks      int64 `json:"free_blocks"`
	AllocatedBlocks int64 `json:"allocated_blocks"`
}
type ErrorResponse struct {
	Error string `json:"error"`
}

/**
 * HTTP Handlers
 */
/**
 * POST /allocate
 * Allocate a new block
 *
 * Example:
 *   curl -X POST http://localhost:8080/allocate
 *   Response: {"block_id":0,"message":"Block allocated successfully"}
 */
func allocateHandler(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "Method not allowed", http.StatusMethodNotAllowed)
		return
	}

	// Call C++ function through cgo
	blockID := int64(C.allocate_block(allocator))

	if blockID == -1 {
		w.WriteHeader(http.StatusServiceUnavailable)
		json.NewEncoder(w).Encode(ErrorResponse{
			Error: "No free blocks available",
		})
		return
	}

	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(http.StatusOK)
	json.NewEncoder(w).Encode(AllocateResponse{
		BlockID: blockID,
		Message: fmt.Sprintf("Block %d allocated successfully (via C++)", blockID),
	})

	// Log for debugging
	log.Printf("Allocated block %d\n", blockID)
}

/**
 * POST /free?block_id=N
 * Free a previously allocated block
 *
 * Example:
 *   curl -X POST http://localhost:8080/free?block_id=0
 *   Response: {"block_id":0,"message":"Block freed successfully"}
 */
func freeHandler(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "Method not allowed", http.StatusMethodNotAllowed)
		return
	}

	// Parse block_id from query
	blockIDStr := r.URL.Query().Get("block_id")
	if blockIDStr == "" {
		w.WriteHeader(http.StatusBadRequest)
		json.NewEncoder(w).Encode(ErrorResponse{
			Error: "Missing block_id parameter",
		})
		return
	}

	blockID, err := strconv.ParseInt(blockIDStr, 10, 64)
	if err != nil {
		w.WriteHeader(http.StatusBadRequest)
		json.NewEncoder(w).Encode(ErrorResponse{
			Error: fmt.Sprintf("Invalid block_id: %s", blockIDStr),
		})
		return
	}

	// Call C++ function through cgo
	C.free_block(allocator, C.int64_t(blockID))

	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(http.StatusOK)
	json.NewEncoder(w).Encode(FreeResponse{
		BlockID: blockID,
		Message: fmt.Sprintf("Block %d freed successfully", blockID),
	})

	log.Printf("Freed block %d\n", blockID)
}

/**
 * GET /status?block_id=N
 * Check if a block is allocated
 *
 * Example:
 *   curl http://localhost:8080/status?block_id=0
 *   Response: {"block_id":0,"is_allocated":true}
 */
func statusHandler(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodGet {
		http.Error(w, "Method not allowed", http.StatusMethodNotAllowed)
		return
	}

	// Parse block_id from query
	blockIDStr := r.URL.Query().Get("block_id")
	if blockIDStr == "" {
		w.WriteHeader(http.StatusBadRequest)
		json.NewEncoder(w).Encode(ErrorResponse{
			Error: "Missing block_id parameter",
		})
		return
	}

	blockID, err := strconv.ParseInt(blockIDStr, 10, 64)
	if err != nil {
		w.WriteHeader(http.StatusBadRequest)
		json.NewEncoder(w).Encode(ErrorResponse{
			Error: fmt.Sprintf("Invalid block_id: %s", blockIDStr),
		})
		return
	}

	// Call C++ function through cgo
	isAllocated := int(C.is_block_allocated(allocator, C.int64_t(blockID)))

	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(http.StatusOK)
	json.NewEncoder(w).Encode(StatusResponse{
		BlockID:     blockID,
		IsAllocated: isAllocated == 1,
	})
}

/**
 * GET /stats
 * Get overall storage statistics
 *
 * Example:
 *   curl http://localhost:8080/stats
 *   Response: {"total_blocks":1000,"free_blocks":999,"allocated_blocks":1}
 */
func statsHandler(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodGet {
		http.Error(w, "Method not allowed", http.StatusMethodNotAllowed)
		return
	}

	// Call C++ function through cgo
	freeCount := int64(C.get_free_count(allocator))
	totalBlocks := int64(1000) // Must match what we created
	allocatedCount := totalBlocks - freeCount

	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(http.StatusOK)
	json.NewEncoder(w).Encode(StatsResponse{
		TotalBlocks:     totalBlocks,
		FreeBlocks:      freeCount,
		AllocatedBlocks: allocatedCount,
	})
}

/**
 * GET /health
 * Health check endpoint (for monitoring)
 */
func healthHandler(w http.ResponseWriter, r *http.Request) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(http.StatusOK)
	json.NewEncoder(w).Encode(map[string]string{
		"status": "healthy",
	})
}

/**
 * Main function
* Initialize and start server
*/
func main() {
	// Initialize: Create C++ allocator with 1000 blocks
	numBlocks := 1000
	log.Printf("Creating allocator with %d blocks...\n", numBlocks)
	allocator = C.create_allocator(C.int(numBlocks))
	// Cleanup: Ensure allocator is destroyed on exit
	defer func() {
		log.Println("Cleaning up...")
		C.destroy_allocator(allocator)
	}()
	// Register HTTP handlers
	http.HandleFunc("/allocate", allocateHandler)
	http.HandleFunc("/free", freeHandler)
	http.HandleFunc("/status", statusHandler)
	http.HandleFunc("/stats", statsHandler)
	http.HandleFunc("/health", healthHandler)
	// Start server
	addr := ":8080"
	log.Printf("StorageSim API (Go + C++) listening on %s\n", addr)
	log.Printf("Endpoints:")
	log.Printf("  POST   /allocate  - Allocate a block")
	log.Printf("  POST   /free?block_id=N    - Free a block")
	log.Printf("  GET  /status?block_id=N      Check block status")
	log.Printf("  GET    /stats - Get statistics")
	log.Printf("  GET    /health  -Health check")

	if err := http.ListenAndServe(addr, nil); err != nil {
		log.Fatalf("Server error: %v\n", err)
	}
}
