#ifndef MGKL_LOGKIT_BACKEND_CALLBACK_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_CALLBACK_BACKEND_H_

#include <functional>
#include <utility>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Forwards records to an arbitrary callback. The callback must be thread-safe
// when the backend is used from multiple threads.
class CallbackBackend final : public LogBackend {
 public:
  using Callback = std::function<void(const LogRecord&)>;

  explicit CallbackBackend(Callback callback)
      : callback_(std::move(callback)) {}

  void Write(const LogRecord& record) override {
    if (callback_) callback_(record);
  }

  void Flush() override {}

 private:
  Callback callback_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_CALLBACK_BACKEND_H_
