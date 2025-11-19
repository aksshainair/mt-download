#include <IO/DiskWriter.hpp>
#include <Utils/Logger.hpp>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace mtfd {

DiskWriter::DiskWriter() : fd_(-1) {}

DiskWriter::~DiskWriter() { Close(); }

bool DiskWriter::PrepareFile(const std::string &path, size_t size) {
  std::lock_guard<std::mutex> lock(write_mutex_);

  // Close existing file if open
  if (fd_ >= 0) {
    close(fd_);
  }

  path_ = path;

  // Open file for writing (create if doesn't exist)
  fd_ = open(path.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0644);
  if (fd_ < 0) {
    Logger::Instance().Error("Failed to open file: ", path, " - ",
                             strerror(errno));
    return false;
  }

  // Pre-allocate space using ftruncate (efficient on modern filesystems)
  if (ftruncate(fd_, static_cast<off_t>(size)) != 0) {
    Logger::Instance().Error("Failed to allocate space: ", strerror(errno));
    close(fd_);
    fd_ = -1;
    return false;
  }

  Logger::Instance().Info("File prepared: ", path, " (", size, " bytes)");
  return true;
}

bool DiskWriter::WriteAt(size_t offset, const char *data, size_t size) {
  if (fd_ < 0) {
    Logger::Instance().Error("File not open");
    return false;
  }

  // pwrite is thread-safe on macOS and most POSIX systems
  // It writes at a specific offset without modifying the file position
  ssize_t written = pwrite(fd_, data, size, static_cast<off_t>(offset));

  if (written < 0) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    Logger::Instance().Error("Write failed at offset ", offset, ": ",
                             strerror(errno));
    return false;
  }

  if (static_cast<size_t>(written) != size) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    Logger::Instance().Error("Partial write: expected ", size, " bytes, wrote ",
                             written);
    return false;
  }

  return true;
}

void DiskWriter::Close() {
  std::lock_guard<std::mutex> lock(write_mutex_);

  if (fd_ >= 0) {
    // Sync to disk before closing
    fsync(fd_);
    close(fd_);
    fd_ = -1;
    Logger::Instance().Info("File closed: ", path_);
  }
}

} // namespace mtfd
