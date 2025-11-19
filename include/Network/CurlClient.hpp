#pragma once

#include <Interfaces.hpp>
#include <curl/curl.h>
#include <memory>

namespace mtfd {

/// RAII wrapper for CURL handle
class CurlHandle {
public:
  CurlHandle();
  ~CurlHandle();

  // Non-copyable, movable
  CurlHandle(const CurlHandle &) = delete;
  CurlHandle &operator=(const CurlHandle &) = delete;
  CurlHandle(CurlHandle &&) noexcept;
  CurlHandle &operator=(CurlHandle &&) noexcept;

  CURL *get() const { return handle_; }

private:
  CURL *handle_;
};

/// Implementation of INetworkClient using libcurl
class CurlClient : public INetworkClient {
public:
  CurlClient();
  ~CurlClient() override;

  std::optional<FileMetadata> GetFileMetadata(const std::string &url) override;

  bool DownloadRange(const std::string &url, const ByteRange &range,
                     DataCallback callback) override;

private:
  // libcurl callback for receiving data
  static size_t WriteCallback(char *ptr, size_t size, size_t nmemb,
                              void *userdata);
};

} // namespace mtfd
