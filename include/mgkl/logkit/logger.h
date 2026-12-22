#ifndef MGKL_LOGKIT_LOGGER_H_
#define MGKL_LOGKIT_LOGGER_H_

#include <chrono>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "mgkl/logkit/log_backend.h"
#include "mgkl/logkit/log_level.h"
#include "mgkl/logkit/log_record.h"

namespace mgkl::logkit {

// A cheap, copyable handle to a logging channel.
//
// A default-constructed Logger is a disabled no-op logger, which makes it
// safe to embed in library classes and inject a real logger later.
class Logger {
 public:
  Logger();

  Logger(std::string name, Level level, std::shared_ptr<LogBackend> backend);

  bool ShouldLog(Level level) const noexcept;

  void SetLevel(Level level) noexcept;
  Level GetLevel() const noexcept;

  std::string_view Name() const noexcept;

  void Flush() const;

  // Formats |fmt| at the call site. Prefer the MGKL_LOGKIT_* macros when
  // arguments are expensive to evaluate, because direct calls evaluate
  // arguments before ShouldLog() is checked.
  template <class... Args>
  void Log(Level level, SourceLocation location,
           std::format_string<Args...> fmt, Args&&... args) const {
    if (!ShouldLog(level)) return;
    LogRecord record;
    record.level = level;
    record.timestamp = std::chrono::system_clock::now();
    record.location = location;
    record.thread_id = std::this_thread::get_id();
    record.message = std::format(fmt, std::forward<Args>(args)...);
    Emit(std::move(record));
  }

  explicit operator bool() const noexcept { return state_ != nullptr; }

 private:
  friend class LogManager;

  struct State;

  // Creates a new channel that shares this logger's backend but has its own
  // level and name. Returns a disabled logger if this logger is disabled.
  Logger Derive(std::string name) const;

  void Emit(LogRecord record) const;

  std::shared_ptr<State> state_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_LOGGER_H_
