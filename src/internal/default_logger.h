#ifndef MGKL_LOGKIT_INTERNAL_DEFAULT_LOGGER_H_
#define MGKL_LOGKIT_INTERNAL_DEFAULT_LOGGER_H_

#include "internal/backend.h"

namespace mgkl::logkit {

Logger CreateDefaultLogger(const Config& config);

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_INTERNAL_DEFAULT_LOGGER_H_
