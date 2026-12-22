#ifndef MGKL_LOGKIT_ADAPTER_SPDLOG_H_
#define MGKL_LOGKIT_ADAPTER_SPDLOG_H_

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

struct SpdlogConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::string pattern;
  std::size_t max_files = 0;
  std::size_t max_file_size = 0;

  Logger CreateLogger() const;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_SPDLOG_H_
