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

#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

namespace {

using mgkl::logkit::CreateDefaultLogger;
using mgkl::logkit::DefaultLogger;
using mgkl::logkit::Level;
using mgkl::logkit::LogBackend;
using mgkl::logkit::Logger;
using mgkl::logkit::LoggerConfig;
using mgkl::logkit::LogRecord;
using mgkl::logkit::SetDefaultLogger;
using mgkl::logkit::SourceLocation;
using mgkl::logkit::StreamBackend;
using mgkl::logkit::LevelToStr;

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

  void Flush() override {}

  std::vector<LogRecord> Records() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return records_;
  }

  std::vector<std::string> Messages() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> messages;
    messages.reserve(records_.size());
    for (const LogRecord& record : records_) {
      messages.push_back(record.message);
    }
    return messages;
  }

 private:
  mutable std::mutex mutex_;
  std::vector<LogRecord> records_;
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
  Logger logger(Level::kWarn, backend);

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
  MGKL_LOGKIT_TEST_CHECK(std::string_view(records[0].location.function) ==
                         "TestFilteringAndFields");
  MGKL_LOGKIT_TEST_CHECK(records[0].thread_id == std::this_thread::get_id());
  MGKL_LOGKIT_TEST_CHECK(records[0].timestamp.time_since_epoch().count() > 0);
  MGKL_LOGKIT_TEST_CHECK(records[1].level == Level::kError);
  MGKL_LOGKIT_TEST_CHECK(records[1].message == "error 5");
}

void TestLazyEvaluation() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger(Level::kInfo, backend);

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
}

void TestSetLevel() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger(Level::kError, backend);

  MGKL_LOGKIT_WARN_TO(logger, "warn");
  logger.SetLevel(Level::kDebug);
  MGKL_LOGKIT_DEBUG_TO(logger, "debug");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "debug");
  }
}

void TestStreamBackend() {
  FILE* stream = std::tmpfile();
  MGKL_LOGKIT_TEST_CHECK(stream != nullptr);
  if (stream == nullptr) return;

  auto backend = std::make_shared<StreamBackend>(stream, false);
  Logger logger(Level::kInfo, backend);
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
  Logger color_logger(Level::kInfo, color_backend);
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
    LoggerConfig config;
    config.level = Level::kDebug;
    config.console = false;
    config.file = path;
    Logger logger = CreateDefaultLogger(config);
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

  LoggerConfig empty_config;
  empty_config.console = false;
  Logger disabled = CreateDefaultLogger(empty_config);
  MGKL_LOGKIT_TEST_CHECK(!disabled);
}

void TestGlobalDefaultLogger() {
  Logger lazy = DefaultLogger();
  MGKL_LOGKIT_TEST_CHECK(static_cast<bool>(lazy));

  auto backend = std::make_shared<RecordingBackend>();
  SetDefaultLogger(Logger(Level::kInfo, backend));
  MGKL_LOGKIT_INFO("global {}", 3);
  MGKL_LOGKIT_DEBUG("filtered");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "global 3");
  }
}

void TestConcurrentLogging() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger(Level::kInfo, backend);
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

}  // namespace

int main() {
  TestLevelToStr();
  TestFilteringAndFields();
  TestLazyEvaluation();
  TestNullLogger();
  TestSetLevel();
  TestStreamBackend();
  TestDefaultLoggerWithFile();
  TestGlobalDefaultLogger();
  TestConcurrentLogging();

  std::cout << State().checks << " checks, " << State().failures
            << " failures\n";
  return State().failures == 0 ? 0 : 1;
}
