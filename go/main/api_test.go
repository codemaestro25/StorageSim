package main

import (
	"bytes"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"testing"
)

/**
* Integration tests for API endpoints
*
* These test multiple components working together
 */
// Test helper: Make request and parse JSON response
func makeRequest(t *testing.T, method, url string, body interface{}) *httptest.ResponseRequest {
	var reqBody bytes.Buffer
	if body != nil {
		json.NewEncoder(&reqBody).Encode(body)
	}
	req := httptest.NewRequest(method, url, &reqBody)
	rec := httptest.NewRecorder()
	// Route request to handler
	switch url {
	case "/allocate":
		allocateHandler(rec, req)
	case "/free":
		freeHandler(rec, req)
	case "/write":
		writeHandler(rec, req)
	case "/read":
		readHandler(rec, req)
	case "/stats":
		statsHandler(rec, req)
	}
	return rec
}

// Test 1: Full workflow - allocate, write, read, free
func TestFullWorkflow(t *testing.T) {
	// Reset state
	blocks = make(map[int64][]byte)
	bitmap = make([]bool, 1000)
	// 1. Allocate block
	resp := makeRequest(t, "POST", "/allocate", nil)
	if resp.Code != http.StatusOK {
		t.Fatalf("Allocate failed: %v", resp.Code)
	}
	var allocResp AllocateResponse
	json.NewDecoder(resp.Body).Decode(&allocResp)
	blockID := allocResp.BlockID
	// 2. Write data
	writeData := map[string]interface{}{
		"block_id": blockID,
		"data":     "test data",
	}
	resp = makeRequest(t, "POST", "/write", writeData)
	if resp.Code != http.StatusOK {
		t.Fatalf("Write failed: %v", resp.Code)
	}
	// 3. Read data back
	resp = makeRequest(t, "GET", "/read?block_id="+string(blockID), nil)
	if resp.Code != http.StatusOK {
		t.Fatalf("Read failed: %v", resp.Code)
	}
	var readResp map[string]interface{}
	json.NewDecoder(resp.Body).Decode(&readResp)
	if readResp["data"] != "test data" {
		t.Errorf("Expected 'test data', got '%v'", readResp["data"])
	}
	// 4. Free block
	resp = makeRequest(t, "POST", "/free?block_id="+string(blockID), nil)
	if resp.Code != http.StatusOK {
		t.Fatalf("Free failed: %v", resp.Code)
	}
}

// Test 2: Concurrent requests
func TestConcurrentAllocations(t *testing.T) {
	// Reset state
	blocks = make(map[int64][]byte)
	bitmap = make([]bool, 100)
	const numRequests = 50
	results := make(chan int64, numRequests)
	// Send concurrent allocate requests
	for i := 0; i < numRequests; i++ {
		go func() {
			resp := makeRequest(t, "POST", "/allocate", nil)
			var allocResp AllocateResponse
			json.NewDecoder(resp.Body).Decode(&allocResp)
			results <- allocResp.BlockID
		}()
	}
	// Collect results
	seen := make(map[int64]bool)
	for i := 0; i < numRequests; i++ {
		blockID := <-results
		// Check for duplicates (race condition would cause this)
		if seen[blockID] {
			t.Errorf("Duplicate block ID: %d", blockID)
		}
		seen[blockID] = true
	}
}

// Run tests:
// go test -v
