#ifndef MGKL_LOGKIT_GLOG_BACKEND_H_
#define MGKL_LOGKIT_GLOG_BACKEND_H_

#include <filesystem>
#include <optional>
#include <string>

#include "mgkl/logkit/logkit.h"

namespace mgkl::logkit {

struct GlogConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::string log_dir;
};

template <>
struct LoggerInit<GlogConfig> {
  static bool Run(const GlogConfig& cfg) noexcept;
};

}  // namespace mgkl::logkit

#endif
