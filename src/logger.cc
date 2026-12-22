#include "mgkl/logkit/logger.h"

#include <atomic>
#include <memory>
#include <string>
#include <utility>

namespace mgkl::logkit {

struct Logger::State {
  State(std::string logger_name, Level logger_level,
        std::shared_ptr<LogBackend> log_backend)
      : name(std::move(logger_name)),
        level(logger_level),
        backend(std::move(log_backend)) {}

  std::string name;
  std::atomic<Level> level;
  std::shared_ptr<LogBackend> backend;
};

Logger::Logger() = default;

Logger::Logger(std::string name, Level level,
               std::shared_ptr<LogBackend> backend)
    : state_(std::make_shared<State>(std::move(name), level,
                                     std::move(backend))) {}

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

std::string_view Logger::Name() const noexcept {
  if (!state_) return {};
  return state_->name;
}

void Logger::Flush() const {
  if (state_ && state_->backend) state_->backend->Flush();
}

Logger Logger::Derive(std::string name) const {
  if (!state_) return Logger();
  return Logger(std::move(name), GetLevel(), state_->backend);
}

void Logger::Emit(LogRecord record) const {
  if (!state_ || !state_->backend) return;
  record.logger_name = state_->name;
  state_->backend->Write(record);
}

}  // namespace mgkl::logkit
