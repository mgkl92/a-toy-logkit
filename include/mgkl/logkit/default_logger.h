#ifndef MGKL_LOGKIT_DEFAULT_LOGGER_H_
#define MGKL_LOGKIT_DEFAULT_LOGGER_H_

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

// Writes formatted lines to a non-owned stream.
class StreamBackend final : public LogBackend {
 public:
  explicit StreamBackend(FILE* stream, bool color = false);

  void Write(const LogRecord& record) override;
  void Flush() override;

 private:
  FILE* stream_;
  bool color_;
  std::mutex mutex_;
};

// Appends formatted lines to a file. Opens the file lazily and falls back to
// stderr if it cannot be opened.
class FileBackend final : public LogBackend {
 public:
  explicit FileBackend(std::filesystem::path path);

  void Write(const LogRecord& record) override;
  void Flush() override;

 private:
  void OpenLocked();

  std::filesystem::path path_;
  std::ofstream file_;
  std::mutex mutex_;
};

struct LoggerConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
};

// Builds a logger writing to stderr and/or a file.
Logger CreateDefaultLogger(const LoggerConfig& config);

// Process-wide default logger used by the global MGKL_LOGKIT_* macros.
// Application libraries should prefer injecting a Logger instead.
Logger DefaultLogger();
void SetDefaultLogger(Logger logger);

}  // namespace mgkl::logkit

#define MGKL_LOGKIT_TRACE(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define MGKL_LOGKIT_DEBUG(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define MGKL_LOGKIT_INFO(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define MGKL_LOGKIT_WARN(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define MGKL_LOGKIT_ERROR(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define MGKL_LOGKIT_CRITICAL(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#endif  // MGKL_LOGKIT_DEFAULT_LOGGER_H_
