#ifndef MGKL_LOGKIT_DETAIL_BACKEND_H_
#define MGKL_LOGKIT_DETAIL_BACKEND_H_

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

struct LogRecord {
  Level level = Level::kInfo;
  std::chrono::system_clock::time_point timestamp;
  SourceLocation location;
  std::thread::id thread_id;
  std::string message;
};

// Backend SPI. Implementations must be thread-safe and must not retain
// references to the record after Write() returns.
class LogBackend {
 public:
  virtual ~LogBackend() = default;

  virtual void Write(const LogRecord& record) = 0;
  virtual void Flush() = 0;
};

namespace detail {

struct LoggerAccess {
  static Logger Make(Level level, std::shared_ptr<LogBackend> backend);
  static Logger MakeDisabled(Level level = Level::kOff);
  static bool HasState(const Logger& logger);

  // Replace the target state in place. Returns the previous backend when it
  // differs from the new one; the caller is responsible for flushing it.
  static std::shared_ptr<LogBackend> Reset(Logger& target,
                                           const Logger& source);
  static std::shared_ptr<LogBackend> Reset(
      Logger& target, Level level, std::shared_ptr<LogBackend> backend);
};

}  // namespace detail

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

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_DETAIL_BACKEND_H_
