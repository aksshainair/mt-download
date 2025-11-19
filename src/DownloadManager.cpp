#include <DownloadManager.hpp>
#include <Utils/Logger.hpp>
#include <algorithm>
#include <chrono>
#include <indicators/block_progress_bar.hpp>
#include <indicators/cursor_control.hpp>
#include <iomanip>
#include <sstream>
#include <thread>
#include <vector>

namespace mtfd {

DownloadManager::DownloadManager(std::unique_ptr<INetworkClient> network_client,
                                 std::unique_ptr<IFileWriter> file_writer,
                                 const DownloadConfig &config)
    : network_client_(std::move(network_client)),
      file_writer_(std::move(file_writer)), config_(config),
      is_complete_(false), has_error_(false) {}

DownloadManager::~DownloadManager() {
  if (file_writer_) {
    file_writer_->Close();
  }
}

bool DownloadManager::Start(const std::string &url,
                            const std::string &output_path) {
  // Reset state
  is_complete_ = false;
  has_error_ = false;
  last_error_.clear();

  // Step 1: Get file metadata
  Logger::Instance().Info("Fetching file metadata...");
  auto metadata = network_client_->GetFileMetadata(url);

  if (!metadata) {
    SetError("Failed to get file metadata");
    return false;
  }

  Logger::Instance().Info("File size: ", metadata->total_size, " bytes");
  Logger::Instance().Info("Supports range requests: ",
                          metadata->supports_ranges ? "yes" : "no");

  // Step 2: Prepare output file
  Logger::Instance().Info("Preparing output file...");
  if (!file_writer_->PrepareFile(output_path, metadata->total_size)) {
    SetError("Failed to prepare output file");
    return false;
  }

  // Step 3: Initialize progress tracker
  progress_tracker_ = std::make_unique<ProgressTracker>(metadata->total_size);

  // Step 4: Calculate chunks
  auto chunks = CalculateChunks(metadata->total_size);
  Logger::Instance().Info("Split into ", chunks.size(), " chunks");
  Logger::Instance().Info("Starting download with ", config_.num_threads,
                          " threads...");
  Logger::Instance().Info(""); // Blank line before progress bars

  // Initialize thread progress trackers
  thread_progress_.clear();
  for (size_t i = 0; i < config_.num_threads; ++i) {
    thread_progress_.push_back(std::make_unique<ThreadProgress>());
  }

  // Step 5: Launch download threads FIRST
  std::vector<std::thread> threads;
  size_t chunk_index = 0;
  std::mutex chunk_mutex;
  std::atomic<bool> progress_ready{false};

  // Worker lambda that pulls chunks from the queue
  auto worker = [&](size_t thread_id) {
    while (true) {
      // Get next chunk (thread-safe)
      ByteRange range;
      {
        std::lock_guard<std::mutex> lock(chunk_mutex);
        if (chunk_index >= chunks.size() || has_error_) {
          break;
        }
        range = chunks[chunk_index];
        chunk_index++;
      }

      // Reset this thread's progress for the new chunk
      thread_progress_[thread_id]->Reset(range.size());

      // Download this chunk
      DownloadChunk(url, range, thread_id);

      // Mark thread as inactive after completing chunk
      thread_progress_[thread_id]->active.store(false);

      // Exit if error occurred
      if (has_error_) {
        break;
      }
    }
  };

  // Launch threads
  for (size_t i = 0; i < config_.num_threads; ++i) {
    threads.emplace_back(worker, i);
  }

  // Small delay to let threads start
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  // Step 6: NOW create and display progress bars
  using namespace indicators;

  // Hide cursor for cleaner output
  show_console_cursor(false);

  // Create vector of unique_ptr to progress bars (for ownership)
  // BlockProgressBar will print itself automatically when created
  std::vector<std::unique_ptr<BlockProgressBar>> thread_bars;
  for (size_t i = 0; i < config_.num_threads; ++i) {
    thread_bars.push_back(std::make_unique<BlockProgressBar>(
        option::BarWidth{40}, option::Start{"["}, option::End{"]"},
        option::PrefixText{"Thread " + std::to_string(i + 1) + " "},
        option::ForegroundColor{Color::cyan},
        option::FontStyles{std::vector<FontStyle>{FontStyle::bold}}));
  }

  // Create global progress bar
  auto global_bar = std::make_unique<BlockProgressBar>(
      option::BarWidth{40}, option::Start{"["}, option::End{"]"},
      option::PrefixText{"TOTAL    "}, option::ForegroundColor{Color::green},
      option::FontStyles{std::vector<FontStyle>{FontStyle::bold}});

  std::cout << std::endl; // Extra line for spacing

  progress_ready.store(true);

  // Progress monitoring thread
  std::thread progress_thread([&]() {
    bool started = false;

    while (!is_complete_ && !has_error_) {
      // Move cursor up to redraw all bars
      if (started) {
        std::cout << "\033[" << (config_.num_threads + 1)
                  << "A"; // Move up (threads + global)
      }

      // Update and print each thread's progress bar
      for (size_t i = 0; i < config_.num_threads; ++i) {
        if (thread_progress_[i]->active.load()) {
          size_t downloaded = thread_progress_[i]->GetDownloaded();
          size_t total = thread_progress_[i]->GetTotal();
          if (total > 0) {
            float progress = (static_cast<float>(downloaded) / total) * 100.0f;
            thread_bars[i]->set_progress(progress);
          }
        } else {
          thread_bars[i]->set_progress(100); // Completed
        }
        // Pass true to suppress newline from library, we print it manually
        thread_bars[i]->print_progress(true);
        std::cout << "\n";
      }

      // Update and print global progress bar
      double global_progress = progress_tracker_->GetPercentage();
      global_bar->set_progress(global_progress);
      global_bar->print_progress(true);
      std::cout << "\n";

      std::cout << std::flush;
      started = true;

      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Final update to ensure 100% is shown correctly
    if (started) {
      std::cout << "\033[" << (config_.num_threads + 1) << "A";
    }

    for (size_t i = 0; i < config_.num_threads; ++i) {
      thread_bars[i]->set_progress(100);
      thread_bars[i]->print_progress(true);
      std::cout << "\n";
    }
    global_bar->set_progress(100);
    global_bar->print_progress(true);
    std::cout << "\n";
    std::cout << std::flush;

    // Ensure we leave the progress area completely so subsequent logs don't
    // overwrite bars
    std::cout << std::endl;
  });

  // Wait for all download threads to complete
  for (auto &thread : threads) {
    thread.join();
  }

  // Stop progress monitoring
  is_complete_ = true;
  if (progress_thread.joinable()) {
    progress_thread.join();
  }

  // Show cursor again
  show_console_cursor(true);

  // Close the file
  file_writer_->Close();

  Logger::Instance().Info(""); // Blank line after progress bars

  return !has_error_;
}

double DownloadManager::GetProgress() const {
  if (!progress_tracker_) {
    return 0.0;
  }
  return progress_tracker_->GetPercentage();
}

bool DownloadManager::IsComplete() const {
  return is_complete_.load(std::memory_order_relaxed);
}

std::string DownloadManager::GetLastError() const {
  std::lock_guard<std::mutex> lock(error_mutex_);
  return last_error_;
}

std::vector<ByteRange>
DownloadManager::CalculateChunks(size_t file_size) const {
  std::vector<ByteRange> chunks;

  // Calculate chunk size
  size_t chunk_size = file_size / config_.num_threads;

  // Ensure minimum chunk size
  if (chunk_size < config_.chunk_size_min) {
    chunk_size = config_.chunk_size_min;
  }

  // Split into chunks
  size_t offset = 0;
  while (offset < file_size) {
    ByteRange range;
    range.start = offset;
    range.end = std::min(offset + chunk_size - 1, file_size - 1);

    chunks.push_back(range);
    offset = range.end + 1;
  }

  return chunks;
}

void DownloadManager::DownloadChunk(const std::string &url,
                                    const ByteRange &range, size_t thread_id) {
  // Track offset within this chunk
  size_t local_offset = 0;

  auto callback = [&](const char *data, size_t size) {
    // Write data to file at the correct offset
    if (!file_writer_->WriteAt(range.start + local_offset, data, size)) {
      SetError("Failed to write data to file");
      return;
    }

    // Update local offset and progress
    local_offset += size;
    progress_tracker_->AddProgress(size);
    thread_progress_[thread_id]->AddProgress(size);
  };

  // Download the range
  if (!network_client_->DownloadRange(url, range, callback)) {
    SetError("Failed to download chunk");
  }
}

void DownloadManager::SetError(const std::string &error) {
  std::lock_guard<std::mutex> lock(error_mutex_);
  if (!has_error_) {
    has_error_ = true;
    last_error_ = error;
    Logger::Instance().Error(error);
  }
}

} // namespace mtfd
