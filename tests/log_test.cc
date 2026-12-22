#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "internal/backend.h"
#include "internal/default_backends.h"
#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

namespace {

using mgkl::logkit::Config;
using mgkl::logkit::Level;
using mgkl::logkit::LevelToStr;
using mgkl::logkit::LogBackend;
using mgkl::logkit::Logger;
using mgkl::logkit::LoggerRegistry;
using mgkl::logkit::LogRecord;
using mgkl::logkit::StreamBackend;
using mgkl::logkit::detail::LoggerAccess;

struct TestState {
  int checks = 0;
  int failures = 0;
};

TestState& State() {
  static TestState state;
  return state;
}

#define MGKL_LOGKIT_TEST_CHECK(condition) \
  do { \
    ++State().checks; \
    if (!(condition)) { \
      ++State().failures; \
      std::cerr << __FILE__ << ":" << __LINE__ \
                << ": check failed: " << #condition << "\n"; \
    } \
  } while (0)

class RecordingBackend final : public LogBackend {
 public:
  void Write(const LogRecord& record) override {
    std::lock_guard<std::mutex> lock(mutex_);
    records_.push_back(record);
  }

  void Flush() override {
    std::lock_guard<std::mutex> lock(mutex_);
    ++flush_count_;
  }

  std::vector<LogRecord> Records() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return records_;
  }

  std::vector<std::string> Messages() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> messages;
    messages.reserve(records_.size());
    std::transform(records_.begin(), records_.end(),
                   std::back_inserter(messages),
                   [](const LogRecord& record) { return record.message; });
    return messages;
  }

  int FlushCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return flush_count_;
  }

 private:
  mutable std::mutex mutex_;
  std::vector<LogRecord> records_;
  int flush_count_ = 0;
};

int NextValue(int* counter) {
  ++(*counter);
  return *counter;
}

void TestLevelToStr() {
  MGKL_LOGKIT_TEST_CHECK(std::string_view(LevelToStr(Level::kInfo)) ==
                         "INFO");
  MGKL_LOGKIT_TEST_CHECK(std::string_view(LevelToStr(Level::kCritical)) ==
                         "CRITICAL");
}

void TestFilteringAndFields() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kWarn, backend);

  MGKL_LOGKIT_TRACE_TO(logger, "trace {}", 1);
  MGKL_LOGKIT_DEBUG_TO(logger, "debug {}", 2);
  MGKL_LOGKIT_INFO_TO(logger, "info {}", 3);
  MGKL_LOGKIT_WARN_TO(logger, "warn {}", 4);
  MGKL_LOGKIT_ERROR_TO(logger, "error {}", 5);

  const std::vector<LogRecord> records = backend->Records();
  MGKL_LOGKIT_TEST_CHECK(records.size() == 2);
  if (records.size() != 2) return;

  MGKL_LOGKIT_TEST_CHECK(records[0].level == Level::kWarn);
  MGKL_LOGKIT_TEST_CHECK(records[0].message == "warn 4");
  MGKL_LOGKIT_TEST_CHECK(records[0].location.line > 0);
  MGKL_LOGKIT_TEST_CHECK(
      std::string_view(records[0].location.function)
          .find("TestFilteringAndFields") != std::string_view::npos);
  MGKL_LOGKIT_TEST_CHECK(records[0].thread_id == std::this_thread::get_id());
  MGKL_LOGKIT_TEST_CHECK(records[0].timestamp.time_since_epoch().count() > 0);
  MGKL_LOGKIT_TEST_CHECK(records[1].level == Level::kError);
  MGKL_LOGKIT_TEST_CHECK(records[1].message == "error 5");
}

void TestLazyEvaluation() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kInfo, backend);

  int evaluations = 0;
  MGKL_LOGKIT_DEBUG_TO(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  MGKL_LOGKIT_INFO_TO(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 1);
  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "value=1");
  }
}

void TestNullLogger() {
  Logger logger;
  MGKL_LOGKIT_TEST_CHECK(!logger);
  MGKL_LOGKIT_TEST_CHECK(!logger.ShouldLog(Level::kError));
  MGKL_LOGKIT_TEST_CHECK(logger.GetLevel() == Level::kOff);

  int evaluations = 0;
  MGKL_LOGKIT_ERROR_TO(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  logger.SetLevel(Level::kTrace);
  MGKL_LOGKIT_TEST_CHECK(logger.GetLevel() == Level::kOff);
  logger.Flush();
  logger.Shutdown();
}

void TestSetLevel() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kError, backend);

  MGKL_LOGKIT_WARN_TO(logger, "warn");
  logger.SetLevel(Level::kDebug);
  MGKL_LOGKIT_DEBUG_TO(logger, "debug");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "debug");
  }
}

void TestLevelMethods() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kTrace, backend);

  logger.Trace("trace {}", 1);
  logger.Debug("debug {}", 2);
  logger.Info("info {}", 3);
  logger.Warn("warn {}", 4);
  logger.Error("error {}", 5);
  logger.Critical("critical {}", 6);

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 6);
  if (messages.size() == 6) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "trace 1");
    MGKL_LOGKIT_TEST_CHECK(messages[1] == "debug 2");
    MGKL_LOGKIT_TEST_CHECK(messages[2] == "info 3");
    MGKL_LOGKIT_TEST_CHECK(messages[3] == "warn 4");
    MGKL_LOGKIT_TEST_CHECK(messages[4] == "error 5");
    MGKL_LOGKIT_TEST_CHECK(messages[5] == "critical 6");
  }
}

void TestStreamBackend() {
  FILE* stream = std::tmpfile();
  MGKL_LOGKIT_TEST_CHECK(stream != nullptr);
  if (stream == nullptr) return;

  auto backend = std::make_shared<StreamBackend>(stream, false);
  Logger logger = LoggerAccess::Make(Level::kInfo, backend);
  MGKL_LOGKIT_INFO_TO(logger, "stream message {}", 7);
  backend->Flush();

  std::rewind(stream);
  char buffer[512] = {};
  const std::size_t read = std::fread(buffer, 1, sizeof(buffer) - 1, stream);
  const std::string output(buffer, read);
  std::fclose(stream);

  MGKL_LOGKIT_TEST_CHECK(output.find("[INFO]") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(output.find("stream message 7") !=
                         std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(!output.empty() && output.back() == '\n');

  FILE* color_stream = std::tmpfile();
  MGKL_LOGKIT_TEST_CHECK(color_stream != nullptr);
  if (color_stream == nullptr) return;

  auto color_backend = std::make_shared<StreamBackend>(color_stream, true);
  Logger color_logger = LoggerAccess::Make(Level::kInfo, color_backend);
  MGKL_LOGKIT_WARN_TO(color_logger, "colored");
  color_backend->Flush();

  std::rewind(color_stream);
  char color_buffer[512] = {};
  const std::size_t color_read =
      std::fread(color_buffer, 1, sizeof(color_buffer) - 1, color_stream);
  const std::string color_output(color_buffer, color_read);
  std::fclose(color_stream);

  MGKL_LOGKIT_TEST_CHECK(color_output.find("\x1b[") != std::string::npos);
}

void TestDefaultLoggerWithFile() {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "mgkl_logkit_test_default";
  std::error_code error;
  std::filesystem::remove_all(dir, error);
  std::filesystem::create_directories(dir, error);
  const std::filesystem::path path = dir / "app.log";

  {
    Config config;
    config.level = Level::kDebug;
    config.console = false;
    config.file = path;
    Logger logger;
    MGKL_LOGKIT_TEST_CHECK(logger.Init(config));
    MGKL_LOGKIT_DEBUG_TO(logger, "file message {}", 42);
    logger.Flush();
  }

  std::string content;
  {
    std::ifstream in(path);
    content.assign((std::istreambuf_iterator<char>(in)),
                   std::istreambuf_iterator<char>());
  }
  MGKL_LOGKIT_TEST_CHECK(content.find("[DEBUG]") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(content.find("file message 42") !=
                         std::string::npos);
  std::filesystem::remove_all(dir, error);

  Config empty_config;
  empty_config.console = false;
  Logger disabled;
  MGKL_LOGKIT_TEST_CHECK(!disabled.Init(empty_config));
  MGKL_LOGKIT_TEST_CHECK(!disabled);
  MGKL_LOGKIT_TEST_CHECK(!disabled.ShouldLog(Level::kError));
}

struct TestConfig {
  Level level = Level::kInfo;
  std::shared_ptr<RecordingBackend> backend;

  Logger CreateLogger() const {
    return LoggerAccess::Make(level, backend);
  }
};

void TestLoggerInitWithConfig() {
  auto first_backend = std::make_shared<RecordingBackend>();
  auto second_backend = std::make_shared<RecordingBackend>();

  TestConfig first_config;
  first_config.level = Level::kDebug;
  first_config.backend = first_backend;
  TestConfig second_config;
  second_config.level = Level::kDebug;
  second_config.backend = second_backend;

  Logger logger;
  MGKL_LOGKIT_TEST_CHECK(logger.Init(first_config));
  Logger copy = logger;
  MGKL_LOGKIT_DEBUG_TO(copy, "one");

  MGKL_LOGKIT_TEST_CHECK(logger.Init(second_config));
  MGKL_LOGKIT_DEBUG_TO(copy, "two");

  LoggerRegistry::Register("init_app", logger);
  Logger registry_handle = LoggerRegistry::Get("init_app");
  MGKL_LOGKIT_TEST_CHECK(registry_handle.Init(first_config));
  MGKL_LOGKIT_DEBUG_TO(logger, "three");

  const std::vector<std::string> first_messages = first_backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(first_messages.size() == 2);
  if (first_messages.size() == 2) {
    MGKL_LOGKIT_TEST_CHECK(first_messages[0] == "one");
    MGKL_LOGKIT_TEST_CHECK(first_messages[1] == "three");
  }
  const std::vector<std::string> second_messages = second_backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(second_messages.size() == 1);
  if (second_messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(second_messages[0] == "two");
  }

  TestConfig disabled_config;
  Logger disabled;
  MGKL_LOGKIT_TEST_CHECK(!disabled.Init(disabled_config));
  MGKL_LOGKIT_TEST_CHECK(!disabled);
}

void TestRegistryDefault() {
  Logger lazy = LoggerRegistry::Default();
  MGKL_LOGKIT_TEST_CHECK(static_cast<bool>(lazy));

  auto backend = std::make_shared<RecordingBackend>();
  LoggerRegistry::SetDefault(LoggerAccess::Make(Level::kInfo, backend));
  MGKL_LOGKIT_INFO("global {}", 3);
  MGKL_LOGKIT_DEBUG("filtered");
  MGKL_LOGKIT_INFO_TO(lazy, "lazy {}", 4);

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 2);
  if (messages.size() == 2) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "global 3");
    MGKL_LOGKIT_TEST_CHECK(messages[1] == "lazy 4");
  }
}

void TestRegistryNamedSwitch() {
  auto first_backend = std::make_shared<RecordingBackend>();
  auto second_backend = std::make_shared<RecordingBackend>();

  Logger first = LoggerAccess::Make(Level::kInfo, first_backend);
  LoggerRegistry::Register("app", first);
  Logger handle = LoggerRegistry::Get("app");

  MGKL_LOGKIT_INFO_TO(handle, "one");
  MGKL_LOGKIT_TEST_CHECK(first_backend->Messages().size() == 1);

  Logger second = LoggerAccess::Make(Level::kInfo, second_backend);
  LoggerRegistry::Register("app", second);

  MGKL_LOGKIT_INFO_TO(handle, "two");
  MGKL_LOGKIT_INFO_TO(first, "three");

  MGKL_LOGKIT_TEST_CHECK(first_backend->Messages().size() == 1);
  const std::vector<std::string> messages = second_backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 2);
  if (messages.size() == 2) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "two");
    MGKL_LOGKIT_TEST_CHECK(messages[1] == "three");
  }

  LoggerRegistry::Register("disabled", Logger());
  Logger disabled = LoggerRegistry::Get("disabled");
  MGKL_LOGKIT_TEST_CHECK(!disabled);
  LoggerRegistry::Register(
      "disabled", LoggerAccess::Make(Level::kInfo, first_backend));
  MGKL_LOGKIT_TEST_CHECK(static_cast<bool>(disabled));
  MGKL_LOGKIT_INFO_TO(disabled, "revived");
  MGKL_LOGKIT_TEST_CHECK(first_backend->Messages().size() == 2);
}

void TestRegistryGetMissing() {
  auto backend = std::make_shared<RecordingBackend>();
  LoggerRegistry::SetDefault(LoggerAccess::Make(Level::kInfo, backend));
  Logger missing = LoggerRegistry::Get("missing");
  MGKL_LOGKIT_INFO_TO(missing, "fallback");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "fallback");
  }
}

void TestRegistryFlush() {
  auto named_backend = std::make_shared<RecordingBackend>();
  auto default_backend = std::make_shared<RecordingBackend>();
  LoggerRegistry::Register(
      "flush", LoggerAccess::Make(Level::kInfo, named_backend));
  LoggerRegistry::SetDefault(
      LoggerAccess::Make(Level::kInfo, default_backend));
  LoggerRegistry::Flush();

  MGKL_LOGKIT_TEST_CHECK(named_backend->FlushCount() >= 1);
  MGKL_LOGKIT_TEST_CHECK(default_backend->FlushCount() >= 1);
}

void TestConcurrentLogging() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kInfo, backend);
  constexpr int kThreads = 4;
  constexpr int kPerThread = 200;

  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([logger, t]() mutable {
      for (int i = 0; i < kPerThread; ++i) {
        MGKL_LOGKIT_INFO_TO(logger, "thread {} iter {}", t, i);
      }
    });
  }
  for (std::thread& thread : threads) thread.join();

  MGKL_LOGKIT_TEST_CHECK(backend->Records().size() ==
                         kThreads * kPerThread);
}

void TestConcurrentSwitch() {
  auto first = std::make_shared<RecordingBackend>();
  auto second = std::make_shared<RecordingBackend>();
  LoggerRegistry::Register(
      "concurrent", LoggerAccess::Make(Level::kInfo, first));
  Logger logger = LoggerRegistry::Get("concurrent");
  constexpr int kThreads = 4;
  constexpr int kPerThread = 200;

  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([logger, t]() mutable {
      for (int i = 0; i < kPerThread; ++i) {
        MGKL_LOGKIT_INFO_TO(logger, "switch {} {}", t, i);
      }
    });
  }
  for (int i = 0; i < 100; ++i) {
    auto backend = (i % 2 == 0) ? second : first;
    LoggerRegistry::Register(
        "concurrent", LoggerAccess::Make(Level::kInfo, backend));
  }
  for (std::thread& thread : threads) thread.join();

  const std::size_t total =
      first->Messages().size() + second->Messages().size();
  MGKL_LOGKIT_TEST_CHECK(total == kThreads * kPerThread);
}

void TestRegistryShutdown() {
  auto backend = std::make_shared<RecordingBackend>();
  LoggerRegistry::Register(
      "shutdown", LoggerAccess::Make(Level::kInfo, backend));
  Logger handle = LoggerRegistry::Get("shutdown");
  MGKL_LOGKIT_INFO_TO(handle, "before");

  LoggerRegistry::Shutdown();
  MGKL_LOGKIT_TEST_CHECK(!handle);
  MGKL_LOGKIT_INFO_TO(handle, "after");
  MGKL_LOGKIT_TEST_CHECK(backend->Messages().size() == 1);

  LoggerRegistry::Shutdown();
  MGKL_LOGKIT_TEST_CHECK(!LoggerRegistry::Default());
}

}  // namespace

int main() {
  TestLevelToStr();
  TestFilteringAndFields();
  TestLazyEvaluation();
  TestNullLogger();
  TestSetLevel();
  TestLevelMethods();
  TestStreamBackend();
  TestDefaultLoggerWithFile();
  TestLoggerInitWithConfig();
  TestRegistryDefault();
  TestRegistryNamedSwitch();
  TestRegistryGetMissing();
  TestRegistryFlush();
  TestConcurrentLogging();
  TestConcurrentSwitch();
  TestRegistryShutdown();

  std::cout << State().checks << " checks, " << State().failures
            << " failures\n";
  return State().failures == 0 ? 0 : 1;
}
