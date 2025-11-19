#pragma once

#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace mtfd {

enum class LogLevel { DEBUG, INFO, WARNING, ERROR };

/// Thread-safe logger
class Logger {
public:
  static Logger &Instance() {
    static Logger instance;
    return instance;
  }

  template <typename... Args> void Log(LogLevel level, Args &&...args) {
    std::lock_guard<std::mutex> lock(mutex_);

    std::ostringstream oss;
    oss << "[" << LevelToString(level) << "] ";
    (oss << ... << args);
    std::cout << oss.str() << std::endl;
  }

  template <typename... Args> void Debug(Args &&...args) {
    Log(LogLevel::DEBUG, std::forward<Args>(args)...);
  }

  template <typename... Args> void Info(Args &&...args) {
    Log(LogLevel::INFO, std::forward<Args>(args)...);
  }

  template <typename... Args> void Warning(Args &&...args) {
    Log(LogLevel::WARNING, std::forward<Args>(args)...);
  }

  template <typename... Args> void Error(Args &&...args) {
    Log(LogLevel::ERROR, std::forward<Args>(args)...);
  }

private:
  Logger() = default;
  std::mutex mutex_;

  const char *LevelToString(LogLevel level) const {
    switch (level) {
    case LogLevel::DEBUG:
      return "DEBUG";
    case LogLevel::INFO:
      return "INFO";
    case LogLevel::WARNING:
      return "WARN";
    case LogLevel::ERROR:
      return "ERROR";
    default:
      return "UNKNOWN";
    }
  }
};

} // namespace mtfd
