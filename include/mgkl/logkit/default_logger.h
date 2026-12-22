#ifndef MGKL_LOGKIT_DEFAULT_LOGGER_H_
#define MGKL_LOGKIT_DEFAULT_LOGGER_H_

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

// Builds a logger writing to stderr and/or a file. Returns a disabled logger
// when both outputs are disabled.
Logger CreateDefaultLogger(const Config& config);

}  // namespace mgkl::logkit

#define MGKL_LOGKIT_TRACE(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LoggerRegistry::Default(), \
                     ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define MGKL_LOGKIT_DEBUG(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LoggerRegistry::Default(), \
                     ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define MGKL_LOGKIT_INFO(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LoggerRegistry::Default(), \
                     ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define MGKL_LOGKIT_WARN(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LoggerRegistry::Default(), \
                     ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define MGKL_LOGKIT_ERROR(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LoggerRegistry::Default(), \
                     ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define MGKL_LOGKIT_CRITICAL(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LoggerRegistry::Default(), \
                     ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#endif  // MGKL_LOGKIT_DEFAULT_LOGGER_H_
