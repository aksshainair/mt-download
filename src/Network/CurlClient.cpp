#include <Network/CurlClient.hpp>
#include <Utils/Logger.hpp>
#include <sstream>

namespace mtfd {

// Global curl initialization (thread-safe)
static struct CurlGlobalInit {
  CurlGlobalInit() { curl_global_init(CURL_GLOBAL_DEFAULT); }
  ~CurlGlobalInit() { curl_global_cleanup(); }
} curl_global_init;

//==============================================================================
// CurlHandle Implementation
//==============================================================================

CurlHandle::CurlHandle() : handle_(curl_easy_init()) {
  if (!handle_) {
    throw std::runtime_error("Failed to initialize CURL handle");
  }
}

CurlHandle::~CurlHandle() {
  if (handle_) {
    curl_easy_cleanup(handle_);
  }
}

CurlHandle::CurlHandle(CurlHandle &&other) noexcept : handle_(other.handle_) {
  other.handle_ = nullptr;
}

CurlHandle &CurlHandle::operator=(CurlHandle &&other) noexcept {
  if (this != &other) {
    if (handle_) {
      curl_easy_cleanup(handle_);
    }
    handle_ = other.handle_;
    other.handle_ = nullptr;
  }
  return *this;
}

//==============================================================================
// CurlClient Implementation
//==============================================================================

CurlClient::CurlClient() = default;
CurlClient::~CurlClient() = default;

std::optional<FileMetadata>
CurlClient::GetFileMetadata(const std::string &url) {
  CurlHandle handle;
  CURL *curl = handle.get();

  // Set URL
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

  // HEAD request (no body)
  curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);

  // Follow redirects
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

  // Set timeout to avoid hanging
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

  // SSL configuration - use system CA bundle
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
  // Let curl use the default CA bundle path
  curl_easy_setopt(curl, CURLOPT_CAINFO, nullptr);

  // Perform the request
  CURLcode res = curl_easy_perform(curl);

  if (res != CURLE_OK) {
    Logger::Instance().Error("CURL HEAD request failed: ",
                             curl_easy_strerror(res));
    return std::nullopt;
  }

  // Check HTTP response code
  long http_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

  if (http_code != 200 && http_code != 206) {
    Logger::Instance().Error("HTTP error: ", http_code);
    return std::nullopt;
  }

  // Get content length
  curl_off_t content_length = 0;
  curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &content_length);

  if (content_length <= 0) {
    // Some servers don't respond well to HEAD requests
    // Try a GET request with Range: bytes=0-0 instead
    Logger::Instance().Info(
        "HEAD request didn't return content length, trying GET with range...");

    CurlHandle handle2;
    CURL *curl2 = handle2.get();

    curl_easy_setopt(curl2, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl2, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl2, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl2, CURLOPT_RANGE, "0-0"); // Request just first byte
    curl_easy_setopt(curl2, CURLOPT_NOBODY, 0L);   // We need the response

    // Discard data
    curl_easy_setopt(curl2, CURLOPT_WRITEFUNCTION, WriteCallback);
    auto dummy_callback = [](const char *, size_t) {};
    DataCallback cb = dummy_callback;
    curl_easy_setopt(curl2, CURLOPT_WRITEDATA, &cb);

    res = curl_easy_perform(curl2);

    if (res != CURLE_OK) {
      Logger::Instance().Error("CURL GET request failed: ",
                               curl_easy_strerror(res));
      return std::nullopt;
    }

    // Try to get content length from Content-Range header
    curl_easy_getinfo(curl2, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,
                      &content_length);

    if (content_length <= 0) {
      Logger::Instance().Error(
          "Failed to get content length from both HEAD and GET requests");
      return std::nullopt;
    }
  }

  // Check if server supports range requests
  // We do this by checking the Accept-Ranges header
  // For simplicity, we'll assume it's supported if content-length exists
  // A production system would parse the actual Accept-Ranges header

  FileMetadata metadata;
  metadata.total_size = static_cast<size_t>(content_length);
  metadata.supports_ranges = true; // Assume true for now
  metadata.content_type = "application/octet-stream";

  return metadata;
}

bool CurlClient::DownloadRange(const std::string &url, const ByteRange &range,
                               DataCallback callback) {
  CurlHandle handle;
  CURL *curl = handle.get();

  // Set URL
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

  // Set byte range
  std::ostringstream range_str;
  range_str << range.start << "-" << range.end;
  curl_easy_setopt(curl, CURLOPT_RANGE, range_str.str().c_str());

  // Follow redirects
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

  // SSL configuration - use system CA bundle
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

  // Set write callback
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &callback);

  // Perform the request
  CURLcode res = curl_easy_perform(curl);

  if (res != CURLE_OK) {
    Logger::Instance().Error("CURL download failed: ", curl_easy_strerror(res));
    return false;
  }

  return true;
}

size_t CurlClient::WriteCallback(char *ptr, size_t size, size_t nmemb,
                                 void *userdata) {
  size_t total_size = size * nmemb;

  auto *callback = static_cast<DataCallback *>(userdata);
  if (callback && *callback) {
    (*callback)(ptr, total_size);
  }

  return total_size;
}

} // namespace mtfd
