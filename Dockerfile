
# Multi-stage build for smaller image size
# Stage 1: Build stage
FROM golang:1.21 AS builder
# Set working directory
WORKDIR /app
# Copy Go module files
COPY go.mod go.sum ./
RUN go mod download
# Copy source code
COPY . .
# Build the application
# CGO_ENABLED=0: Static binary (no dynamic linking)
# -ldflags="-w -s": Strip debug info for smaller size
RUN CGO_ENABLED=0 GOOS=linux go build -ldflags="-w -s" -o storagesim .
# Stage 2: Runtime stage
FROM alpine:latest
# Install ca-certificates (for HTTPS)
RUN apk --no-cache add ca-certificates
WORKDIR /root/
# Copy binary from builder stage
COPY --from=builder /app/storagesim .
# Expose API port
EXPOSE 8080
# Run the application
CMD ["./storagesim"]