#ifndef MGKL_LOGKIT_GLOG_BACKEND_H_
#define MGKL_LOGKIT_GLOG_BACKEND_H_

#include <filesystem>
#include <optional>
#include <string>

#include "mgkl/logkit/logger.h"
#include "mgkl/logkit/logger_factory.h"

namespace mgkl::logkit {

struct GlogConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::string log_dir;
};

template <>
struct LoggerFactory<GlogConfig> {
  static std::optional<Logger> Create(const GlogConfig& config) noexcept;
};

}  // namespace mgkl::logkit

#endif
