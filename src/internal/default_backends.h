#ifndef MGKL_LOGKIT_INTERNAL_DEFAULT_BACKENDS_H_
#define MGKL_LOGKIT_INTERNAL_DEFAULT_BACKENDS_H_

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>

#include "internal/backend.h"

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

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_INTERNAL_DEFAULT_BACKENDS_H_
