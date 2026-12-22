#ifndef MGKL_LOGKIT_LOG_MANAGER_H_
#define MGKL_LOGKIT_LOG_MANAGER_H_

#include <string_view>

#include "mgkl/logkit/logger.h"

namespace mgkl::logkit {

// Owns the process-wide default logger and the named-logger registry.
// Configuration (SetDefault) is intended to happen once during startup.
class LogManager {
 public:
  LogManager() = delete;

  static Logger Default();
  static void SetDefault(Logger logger);
  static Logger Get(std::string_view name);
  static void Shutdown();
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_LOG_MANAGER_H_
