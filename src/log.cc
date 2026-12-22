#include "mgkl/logkit/log.h"

#include <atomic>
#include <memory>
#include <string>
#include <utility>

namespace mgkl::logkit {

struct Logger::State {
  State(Level logger_level, std::shared_ptr<LogBackend> log_backend)
      : level(logger_level), backend(std::move(log_backend)) {}

  std::atomic<Level> level;
  std::shared_ptr<LogBackend> backend;
};

Logger::Logger() = default;

Logger::Logger(Level level, std::shared_ptr<LogBackend> backend)
    : state_(std::make_shared<State>(level, std::move(backend))) {}

bool Logger::ShouldLog(Level level) const noexcept {
  if (!state_ || !state_->backend) return false;
  if (level == Level::kOff) return false;
  return level >= state_->level.load(std::memory_order_relaxed);
}

void Logger::SetLevel(Level level) noexcept {
  if (state_) state_->level.store(level, std::memory_order_relaxed);
}

Level Logger::GetLevel() const noexcept {
  if (!state_) return Level::kOff;
  return state_->level.load(std::memory_order_relaxed);
}

void Logger::Flush() const {
  if (state_ && state_->backend) state_->backend->Flush();
}

void Logger::Emit(LogRecord record) const {
  if (!state_ || !state_->backend) return;
  state_->backend->Write(record);
}

}  // namespace mgkl::logkit
