#ifndef MGKL_LOGKIT_FORMATTER_FORMATTER_H_
#define MGKL_LOGKIT_FORMATTER_FORMATTER_H_

#include <string>

#include "mgkl/logkit/log_record.h"

namespace mgkl::logkit {

// Strategy used by text backends to render a record into one output line.
class Formatter {
 public:
  virtual ~Formatter() = default;

  virtual std::string Format(const LogRecord& record) const = 0;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_FORMATTER_FORMATTER_H_
