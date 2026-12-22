#ifndef MGKL_LOGKIT_ADAPTER_GLOG_H_
#define MGKL_LOGKIT_ADAPTER_GLOG_H_

#include <filesystem>
#include <optional>
#include <string>

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

struct GlogConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::string log_dir;

  Logger CreateLogger() const;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_GLOG_H_
