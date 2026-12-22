#ifndef MGKL_LOGKIT_LOG_H_
#define MGKL_LOGKIT_LOG_H_

#include "mgkl/logkit/log_manager.h"
#include "mgkl/logkit/logger.h"

#define MGKL_LOGKIT_LOG_TO(logger, level, ...) \
  do { \
    auto&& mgkl_logger_ref = (logger); \
    const ::mgkl::logkit::Level mgkl_level = (level); \
    if (mgkl_logger_ref.ShouldLog(mgkl_level)) { \
      mgkl_logger_ref.Log( \
          mgkl_level, \
          ::mgkl::logkit::SourceLocation{__FILE__, __LINE__, __func__}, \
          __VA_ARGS__); \
    } \
  } while (0)

#define MGKL_LOGKIT_TRACE(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LogManager::Default(), \
                     ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define MGKL_LOGKIT_DEBUG(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LogManager::Default(), \
                     ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define MGKL_LOGKIT_INFO(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LogManager::Default(), \
                     ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define MGKL_LOGKIT_WARN(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LogManager::Default(), \
                     ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define MGKL_LOGKIT_ERROR(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LogManager::Default(), \
                     ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define MGKL_LOGKIT_CRITICAL(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::LogManager::Default(), \
                     ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#define MGKL_LOGKIT_TRACE_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define MGKL_LOGKIT_DEBUG_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define MGKL_LOGKIT_INFO_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define MGKL_LOGKIT_WARN_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define MGKL_LOGKIT_ERROR_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define MGKL_LOGKIT_CRITICAL_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#endif  // MGKL_LOGKIT_LOG_H_
