#ifndef MGKL_LOGKIT_FORMATTER_TEXT_FORMATTER_H_
#define MGKL_LOGKIT_FORMATTER_TEXT_FORMATTER_H_

#include <string>

#include "mgkl/logkit/formatter/formatter.h"

namespace mgkl::logkit {

// Renders "YYYY-MM-DD HH:MM:SS.mmm [LEVEL] [logger] [file:line] message".
// The [logger] segment is omitted when logger_name is empty.
class TextFormatter final : public Formatter {
 public:
  explicit TextFormatter(bool color = false);

  std::string Format(const LogRecord& record) const override;

 private:
  bool color_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_FORMATTER_TEXT_FORMATTER_H_
