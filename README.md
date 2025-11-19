# MTFD - Multi-Threaded File Downloader

A high-performance, production-grade command-line file downloader written in modern C++ (C++20). Uses parallel connections to maximize download speed by efficiently utilizing available network bandwidth.

## Features

- ✅ **Multi-threaded Downloads** - Up to 32 parallel connections
- ✅ **HTTP Range Requests** - Splits files into chunks for concurrent downloading
- ✅ **Real-time Progress Tracking** - Live progress updates every second
- ✅ **Resume Support** - Handles partial downloads with byte-range requests
- ✅ **HTTPS Support** - Secure downloads with SSL/TLS verification
- ✅ **Clean Architecture** - SOLID principles with dependency injection
- ✅ **Cross-platform Ready** - macOS, Linux (Windows with minor adaptations)

## Visual Interface

The downloader features a beautiful, real-time command-line interface with per-thread progress tracking:

```
[INFO] Starting download with 8 threads...

Thread 1 [████████████████████████████████████████] 100%
Thread 2 [████████████████████████████████████████] 100%
Thread 3 [████████████████████████████████████████] 100%
Thread 4 [████████████████████████████████████████] 100%
Thread 5 [████████████████████████████████████████] 100%
Thread 6 [████████████████████████████████████████] 100%
Thread 7 [████████████████████████████████████████] 100%
Thread 8 [████████████████████████████████████████] 100%
TOTAL    [████████████████████████████████████████] 100%

✓ Download completed successfully!
```

## Performance

**Benchmark: Ubuntu 22.04.5 ISO (4.76 GB)**

| Threads | Time | Speed | Network Utilization |
|---------|------|-------|---------------------|
| 1 thread | ~29 min | 2.76 MB/s | 31% |
| 8 threads | **8.7 min** | **9.16 MB/s** | **102%** |

**Result: 3.3x faster with multi-threading** 🚀

## Requirements

### System Requirements
- **OS**: macOS 10.15+, Linux (Ubuntu 20.04+, etc.)
- **CPU**: Any modern processor (optimized for Apple Silicon M1/M2/M3)
- **RAM**: Minimal (~10 MB)
- **Disk**: Free space equal to file being downloaded

### Build Dependencies
- **C++ Compiler**: 
  - Clang 10+ (macOS/Linux)
  - GCC 10+ (Linux)
  - Must support C++20
- **CMake**: 3.15 or higher
- **libcurl**: 7.68.0 or higher (with SSL support)
- **pthread**: POSIX threads library

## Installation

### macOS

```bash
# Install dependencies
brew install cmake curl

# Clone or navigate to project directory
cd MTFD

# Build
mkdir build && cd build
cmake ..
make

# The executable will be at: build/mtfd
```

### Linux (Ubuntu/Debian)

```bash
# Install dependencies
sudo apt update
sudo apt install build-essential cmake libcurl4-openssl-dev

# Build
mkdir build && cd build
cmake ..
make
```

### Verification

```bash
# Check the build
./mtfd --help  # Should show usage information
```

## Usage

### Basic Syntax

```bash
./mtfd <URL> <output_file> [num_threads]
```

### Parameters
- `URL` - HTTP/HTTPS URL of the file to download
- `output_file` - Local path where file will be saved
- `num_threads` - (Optional) Number of parallel threads (default: 4, max: 32)

### Examples

```bash
# Download with default 4 threads
./mtfd https://example.com/file.zip output.zip

# Download with 8 threads for better performance
./mtfd https://example.com/large-file.iso output.iso 8

# Single-threaded download
./mtfd https://example.com/file.tar.gz output.tar.gz 1

# Maximum performance with 16 threads
./mtfd https://example.com/huge-file.bin output.bin 16
```

### Timing Downloads

```bash
# macOS/Linux - measure download time
time ./mtfd https://example.com/file.zip output.zip 8
```

## Architecture

### Design Patterns

The downloader implements several production-grade design patterns:

1. **Strategy Pattern** - Pluggable network and file I/O implementations
2. **Dependency Injection** - Loose coupling for testability
3. **RAII** - Automatic resource management
4. **Thread Pool** - Efficient concurrent downloads
5. **Producer-Consumer** - Work distribution across threads
6. **Observer** - Progress tracking callbacks

### Component Structure

```
DownloadManager (Coordinator)
├── INetworkClient (Strategy Interface)
│   └── CurlClient (libcurl implementation)
├── IFileWriter (Strategy Interface)
│   └── DiskWriter (POSIX file I/O)
└── ProgressTracker (Thread-safe monitoring)
```

### Key Components

- **`DownloadManager`** - Orchestrates multi-threaded downloads
- **`CurlClient`** - HTTP/HTTPS network operations using libcurl
- **`DiskWriter`** - Thread-safe file I/O with pwrite()
- **`ProgressTracker`** - Atomic progress monitoring
- **`Logger`** - Thread-safe logging singleton

## Project Structure

```
MTFD/
├── CMakeLists.txt          # Build configuration
├── README.md               # This file
├── .gitignore             # Git ignore rules
├── include/                # Public headers
│   ├── DownloadManager.hpp
│   ├── Interfaces.hpp
│   ├── Network/
│   │   └── CurlClient.hpp
│   ├── IO/
│   │   └── DiskWriter.hpp
│   └── Utils/
│       └── Logger.hpp
└── src/                    # Implementation files
    ├── main.cpp
    ├── DownloadManager.cpp
    ├── Network/
    │   └── CurlClient.cpp
    └── IO/
        └── DiskWriter.cpp
```

## Configuration

Edit [`DownloadConfig`](include/DownloadManager.hpp) to customize:

```cpp
struct DownloadConfig {
  size_t num_threads = 4;           // Number of parallel threads
  size_t chunk_size_min = 1048576;  // Minimum chunk size (1 MB)
  bool show_progress = true;         // Display progress updates
};
```

## Troubleshooting

### SSL Certificate Errors

If you encounter SSL verification errors:

```bash
# The downloader enforces HTTPS security by default
# For servers with certificate issues, use HTTP if available
./mtfd http://example.com/file.zip output.zip 8
```

### "Failed to get content length"

- Server may not support HEAD requests
- Try a different mirror/CDN
- Check if URL is accessible via browser

## Performance Tips

1. **Choose optimal thread count**:
   - Small files (<10 MB): 4 threads
   - Medium files (10-100 MB): 8 threads
   - Large files (>100 MB): 8-16 threads

2. **Use nearby mirrors**: Lower latency = better multi-threading performance

3. **Monitor network**: Use `lsof -i | grep mtfd` to verify concurrent connections

## Development

### Building in Debug Mode

```bash
mkdir build-debug && cd build-debug
cmake -DCMAKE_BUILD_TYPE=Debug ..
make
```

### Running Tests

```bash
# Quick test with small file
./mtfd https://httpbin.org/bytes/102400 test.bin 8

# Verify download
ls -lh test.bin
md5 test.bin
```

## Contributing

This is a learning/demonstration project showcasing:
- Modern C++ (C++20 features)
- Multi-threaded programming
- Clean architecture patterns
- Production-grade error handling

## License

Educational/Personal Use

## Acknowledgments

- Built with [libcurl](https://curl.se/libcurl/)
- Progress bars by [p-ranav/indicators](https://github.com/p-ranav/indicators)
- Inspired by production download managers (aria2, axel)
- Optimized for Apple Silicon (M1/M2/M3)

---

**Built with ❤️ using Modern C++**
