#ifndef MGKL_LOGKIT_SPDLOG_BACKEND_H_
#define MGKL_LOGKIT_SPDLOG_BACKEND_H_

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

#include "mgkl/logkit/logger.h"
#include "mgkl/logkit/logger_factory.h"

namespace mgkl::logkit {

struct SpdlogConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::string pattern;
  std::size_t max_files = 0;
  std::size_t max_file_size = 0;
};

template <>
struct LoggerFactory<SpdlogConfig> {
  static std::optional<Logger> Create(const SpdlogConfig& config) noexcept;
};

}  // namespace mgkl::logkit

#endif
