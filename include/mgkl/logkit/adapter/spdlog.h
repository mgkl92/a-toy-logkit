#ifndef MGKL_LOGKIT_ADAPTER_SPDLOG_H_
#define MGKL_LOGKIT_ADAPTER_SPDLOG_H_

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

// Creates a spdlog-backed logger from the common config. Supported options:
// "pattern", "max_files", and "max_file_size". Unknown options are ignored.
Logger CreateSpdlogLogger(const Config& config);

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_SPDLOG_H_
