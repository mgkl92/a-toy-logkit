#include <atomic>
#include <cstdlib>
#include <memory>
#include <utility>

#include "internal/backend.h"
#include "mgkl/logkit/logkit.h"

namespace mgkl::logkit {
namespace {

struct ModuleState {
  std::atomic<Level> level{Level::kOff};
  std::unique_ptr<LoggerBackend> backend;
};

ModuleState& State() {
  static ModuleState* state = [] {
    auto* created = new ModuleState();
    std::atexit([] { Logger::Shutdown(); });
    return created;
  }();
  return *state;
}

bool ShouldLogUnlocked(Level level) noexcept {
  ModuleState& state = State();
  if (!state.backend || level == Level::kOff) return false;
  const Level threshold = state.level.load(std::memory_order_acquire);
  return threshold != Level::kOff && level >= threshold;
}

void WriteUnlocked(Level level, const char* file, std::uint32_t line_number,
                   const char* function_name, std::string message) {
  if (!ShouldLogUnlocked(level)) return;

  ModuleState& state = State();
  state.backend->Write(level, file != nullptr ? file : "", line_number,
                       function_name != nullptr ? function_name : "", message);
}

}  // namespace

void Logger::Shutdown() noexcept {
  ModuleState& state = State();
  if (state.backend) {
    state.backend->Flush();
    state.backend.reset();
  }
  state.level.store(Level::kOff, std::memory_order_release);
}

bool Logger::IsEnabled() noexcept { return State().backend != nullptr; }

bool Logger::ShouldLog(Level level) noexcept {
  return ShouldLogUnlocked(level);
}

void Logger::SetLevel(Level level) noexcept {
  ModuleState& state = State();
  if (state.backend) state.level.store(level, std::memory_order_release);
}

Level Logger::GetLevel() noexcept {
  ModuleState& state = State();
  if (!state.backend) return Level::kOff;
  return state.level.load(std::memory_order_acquire);
}

void Logger::Flush() noexcept {
  ModuleState& state = State();
  if (state.backend) state.backend->Flush();
}

namespace detail {

bool InstallLogger(Level level,
                   std::unique_ptr<LoggerBackend> backend) noexcept {
  if (!backend) return false;
  ModuleState& state = State();
  if (state.backend) state.backend->Flush();
  state.backend = std::move(backend);
  state.level.store(level, std::memory_order_release);
  return true;
}

void Dispatch(Level level, const char* file, std::uint32_t line_number,
              const char* function_name, std::string message) {
  WriteUnlocked(level, file, line_number, function_name, std::move(message));
}

}  // namespace detail

}  // namespace mgkl::logkit
