#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace mtfd {

/// Represents a byte range for HTTP Range requests
struct ByteRange {
    size_t start;
    size_t end;
    
    size_t size() const { return end - start + 1; }
};

/// Metadata about a remote file
struct FileMetadata {
    size_t total_size;
    bool supports_ranges;
    std::string content_type;
};

/// Callback for receiving downloaded data
/// Parameters: (data_buffer, size)
using DataCallback = std::function<void(const char*, size_t)>;

/// Interface for network operations (abstracts HTTP client)
class INetworkClient {
public:
    virtual ~INetworkClient() = default;
    
    /// Perform HEAD request to get file metadata
    /// @return FileMetadata if successful, nullopt on error
    virtual std::optional<FileMetadata> GetFileMetadata(const std::string& url) = 0;
    
    /// Download a specific byte range from URL
    /// @param url The resource URL
    /// @param range The byte range to download
    /// @param callback Called for each chunk of data received
    /// @return true if successful, false on error
    virtual bool DownloadRange(
        const std::string& url,
        const ByteRange& range,
        DataCallback callback
    ) = 0;
};

/// Interface for file I/O operations
class IFileWriter {
public:
    virtual ~IFileWriter() = default;
    
    /// Prepare a file for writing (allocate space)
    /// @param path Output file path
    /// @param size Total size to allocate
    /// @return true if successful, false on error
    virtual bool PrepareFile(const std::string& path, size_t size) = 0;
    
    /// Write data at a specific offset (thread-safe)
    /// @param offset Byte offset in file
    /// @param data Data buffer
    /// @param size Size of data
    /// @return true if successful, false on error
    virtual bool WriteAt(size_t offset, const char* data, size_t size) = 0;
    
    /// Close the file
    virtual void Close() = 0;
};

} // namespace mtfd
