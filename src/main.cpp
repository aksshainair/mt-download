#include <DownloadManager.hpp>
#include <IO/DiskWriter.hpp>
#include <Network/CurlClient.hpp>
#include <Utils/Logger.hpp>
#include <iostream>
#include <memory>
#include <string>

using namespace mtfd;

void PrintUsage(const char *program_name) {
  std::cout << "Usage: " << program_name
            << " <URL> <output_file> [num_threads]\n";
  std::cout << "  URL          - The URL to download\n";
  std::cout << "  output_file  - Path to save the downloaded file\n";
  std::cout << "  num_threads  - Number of download threads (default: 4)\n";
  std::cout << "\nExample:\n";
  std::cout << "  " << program_name
            << " https://example.com/file.zip output.zip 8\n";
}

int main(int argc, char *argv[]) {
  // Parse command line arguments
  if (argc < 3) {
    PrintUsage(argv[0]);
    return 1;
  }

  std::string url = argv[1];
  std::string output_path = argv[2];

  // Configure download settings
  DownloadConfig config;
  config.num_threads = 4; // Default

  if (argc >= 4) {
    try {
      size_t num_threads = std::stoul(argv[3]);
      if (num_threads == 0 || num_threads > 32) {
        Logger::Instance().Error("Number of threads must be between 1 and 32");
        return 1;
      }
      config.num_threads = num_threads;
    } catch (const std::exception &e) {
      Logger::Instance().Error("Invalid number of threads: ", argv[3]);
      return 1;
    }
  }

  // Display download info
  Logger::Instance().Info("Multi-Threaded File Downloader");
  Logger::Instance().Info("==============================");
  Logger::Instance().Info("URL: ", url);
  Logger::Instance().Info("Output: ", output_path);
  Logger::Instance().Info("Threads: ", config.num_threads);
  Logger::Instance().Info("");

  // Create components and download manager
  try {
    auto network_client = std::make_unique<CurlClient>();
    auto file_writer = std::make_unique<DiskWriter>();

    DownloadManager manager(std::move(network_client), std::move(file_writer),
                            config);

    if (manager.Start(url, output_path)) {
      Logger::Instance().Info("\n✓ Download completed successfully!");
      return 0;
    } else {
      Logger::Instance().Error("\n✗ Download failed!");
      Logger::Instance().Error("Error: ", manager.GetLastError());
      return 1;
    }
  } catch (const std::exception &e) {
    Logger::Instance().Error("Exception: ", e.what());
    return 1;
  }
}
