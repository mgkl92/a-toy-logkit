#include "mgkl/logkit/logger.h"

#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#include "internal/backend.h"

namespace mgkl::logkit {

struct Logger::State {
  std::mutex mutex;
  Level level = Level::kOff;
  std::shared_ptr<LoggerBackend> backend;
};
Logger::Logger() : state_(std::make_shared<State>()) {}

bool Logger::ShouldLog(Level level) const {
  if (!state_) return false;
  std::lock_guard<std::mutex> lock(state_->mutex);
  if (!state_->backend) return false;
  if (level == Level::kOff) return false;
  return level >= state_->level;
}

void Logger::SetLevel(Level level) {
  if (!state_) return;
  std::lock_guard<std::mutex> lock(state_->mutex);
  if (!state_->backend) return;
  state_->level = level;
}

Level Logger::GetLevel() const {
  if (!state_) return Level::kOff;
  std::lock_guard<std::mutex> lock(state_->mutex);
  if (!state_->backend) return Level::kOff;
  return state_->level;
}

void Logger::Flush() const noexcept {
  if (!state_) return;
  std::shared_ptr<LoggerBackend> backend;
  {
    std::lock_guard<std::mutex> lock(state_->mutex);
    backend = state_->backend;
  }
  if (backend) backend->Flush();
}

void Logger::Close() noexcept {
  if (!state_) return;
  std::shared_ptr<LoggerBackend> old;
  {
    std::lock_guard<std::mutex> lock(state_->mutex);
    old = std::move(state_->backend);
    state_->level = Level::kOff;
  }
  if (old) old->Flush();
}

Logger::operator bool() const noexcept {
  if (!state_) return false;
  std::lock_guard<std::mutex> lock(state_->mutex);
  return state_->backend != nullptr;
}

void Logger::Dispatch(Level level, const char* file, std::uint32_t line,
                      const char* function, std::string message) const {
  if (!state_) return;
  std::shared_ptr<LoggerBackend> backend;
  {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (!state_->backend || level == Level::kOff || level < state_->level) {
      return;
    }
    backend = state_->backend;
  }

  LogRecord record;
  record.level = level;
  record.timestamp = std::chrono::system_clock::now();
  record.location.file = file != nullptr ? file : "";
  record.location.line = line;
  record.location.function = function != nullptr ? function : "";
  record.thread_id = std::this_thread::get_id();
  record.message = std::move(message);
  backend->Write(record);
}

namespace detail {

Logger LoggerAccess::Make(Level level, std::shared_ptr<LoggerBackend> backend) {
  Logger logger;
  logger.state_->level = level;
  logger.state_->backend = std::move(backend);
  return logger;
}

}  // namespace detail

}  // namespace mgkl::logkit
