#ifndef MGKL_LOGKIT_DEFAULT_LOGGER_H_
#define MGKL_LOGKIT_DEFAULT_LOGGER_H_

#include <cstddef>
#include <filesystem>
#include <optional>

#include "mgkl/logkit/logger.h"

namespace mgkl::logkit {

enum class ColorMode {
  kAuto,
  kAlways,
  kNever,
};

struct LoggerConfig {
  Level level = Level::kInfo;
  bool console = true;
  ColorMode color = ColorMode::kAuto;
  std::optional<std::filesystem::path> file;
  std::size_t max_file_bytes = 10 * 1024 * 1024;
  int max_files = 5;
  bool async = false;
  std::size_t async_queue_capacity = 8192;
};

// Builds the default logger: a console backend (stderr) plus an optional
// rotating file backend, optionally wrapped in an asynchronous queue.
Logger CreateDefaultLogger(const LoggerConfig& config);

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_DEFAULT_LOGGER_H_
