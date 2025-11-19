#pragma once

#include <Interfaces.hpp>
#include <mutex>
#include <string>

namespace mtfd {

/// Implementation of IFileWriter using POSIX file descriptors
/// Uses pwrite() for thread-safe writes at specific offsets
class DiskWriter : public IFileWriter {
public:
  DiskWriter();
  ~DiskWriter() override;

  // Non-copyable
  DiskWriter(const DiskWriter &) = delete;
  DiskWriter &operator=(const DiskWriter &) = delete;

  bool PrepareFile(const std::string &path, size_t size) override;
  bool WriteAt(size_t offset, const char *data, size_t size) override;
  void Close() override;

private:
  int fd_;
  std::string path_;
  std::mutex write_mutex_; // For error handling synchronization
};

} // namespace mtfd
