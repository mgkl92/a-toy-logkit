#ifndef MGKL_LOGKIT_LOGGER_MACROS_H_
#define MGKL_LOGKIT_LOGGER_MACROS_H_

#include "mgkl/logkit/logger.h"

#define LOG_AT(logger, level, ...)                                       \
  do {                                                                   \
    auto&& mgkl_logger_ref = (logger);                                   \
    const ::mgkl::logkit::Level mgkl_level = (level);                    \
    if (mgkl_logger_ref.ShouldLog(mgkl_level)) {                         \
      mgkl_logger_ref.Log(mgkl_level, ::std::source_location::current(), \
                          __VA_ARGS__);                                  \
    }                                                                    \
  } while (0)

#define LOG_TRACE(logger, ...) \
  LOG_AT(logger, ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define LOG_DEBUG(logger, ...) \
  LOG_AT(logger, ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define LOG_INFO(logger, ...) \
  LOG_AT(logger, ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define LOG_WARN(logger, ...) \
  LOG_AT(logger, ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define LOG_ERROR(logger, ...) \
  LOG_AT(logger, ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define LOG_CRITICAL(logger, ...) \
  LOG_AT(logger, ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#endif
