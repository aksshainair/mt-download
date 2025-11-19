#pragma once

#include "Interfaces.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace mtfd {

/// Configuration for the download
struct DownloadConfig {
  size_t num_threads = 4;
  size_t chunk_size_min = 1024 * 1024; // 1MB minimum per chunk
  bool show_progress = true;
};

/// Thread-safe progress tracking
class ProgressTracker {
public:
  ProgressTracker(size_t total_size)
      : total_size_(total_size), downloaded_(0) {}

  void AddProgress(size_t bytes) {
    downloaded_.fetch_add(bytes, std::memory_order_relaxed);
  }

  size_t GetDownloaded() const {
    return downloaded_.load(std::memory_order_relaxed);
  }

  double GetPercentage() const {
    if (total_size_ == 0)
      return 0.0;
    return (static_cast<double>(downloaded_) / total_size_) * 100.0;
  }

  size_t GetTotalSize() const { return total_size_; }

private:
  size_t total_size_;
  std::atomic<size_t> downloaded_;
};

/// Thread-safe progress tracking for individual threads
struct ThreadProgress {
  std::atomic<size_t> downloaded{0};
  std::atomic<size_t> total{0};
  std::atomic<bool> active{false};

  void Reset(size_t chunk_size) {
    downloaded.store(0);
    total.store(chunk_size);
    active.store(true);
  }

  void AddProgress(size_t bytes) {
    downloaded.fetch_add(bytes, std::memory_order_relaxed);
  }

  double GetPercentage() const {
    size_t t = total.load();
    if (t == 0)
      return 0.0;
    return (static_cast<double>(downloaded.load()) / t) * 100.0;
  }

  size_t GetDownloaded() const { return downloaded.load(); }

  size_t GetTotal() const { return total.load(); }
};

/// Main download orchestrator
class DownloadManager {
public:
  DownloadManager(std::unique_ptr<INetworkClient> network_client,
                  std::unique_ptr<IFileWriter> file_writer,
                  const DownloadConfig &config = DownloadConfig{});

  ~DownloadManager();

  /// Start the download
  /// @param url URL to download
  /// @param output_path Local path to save file
  /// @return true if successful, false on error
  bool Start(const std::string &url, const std::string &output_path);

  /// Get current progress (thread-safe)
  double GetProgress() const;

  /// Check if download is complete
  bool IsComplete() const;

  /// Get last error message
  std::string GetLastError() const;

private:
  std::unique_ptr<INetworkClient> network_client_;
  std::unique_ptr<IFileWriter> file_writer_;
  DownloadConfig config_;

  std::unique_ptr<ProgressTracker> progress_tracker_;
  std::vector<std::unique_ptr<ThreadProgress>> thread_progress_;

  std::atomic<bool> is_complete_;
  std::atomic<bool> has_error_;

  mutable std::mutex error_mutex_;
  std::string last_error_;

  /// Calculate optimal chunks based on file size
  std::vector<ByteRange> CalculateChunks(size_t file_size) const;

  /// Worker function for each thread
  void DownloadChunk(const std::string &url, const ByteRange &range,
                     size_t thread_id);

  /// Set error message (thread-safe)
  void SetError(const std::string &error);
};

} // namespace mtfd
