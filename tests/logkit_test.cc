#include <chrono>
#include <condition_variable>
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
#include <utility>
#include <vector>

#include "mgkl/logkit/backend/async_backend.h"
#include "mgkl/logkit/backend/callback_backend.h"
#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/backend/fanout_backend.h"
#include "mgkl/logkit/backend/filter_backend.h"
#include "mgkl/logkit/log.h"
#include "mgkl/logkit/log_manager.h"
#include "mgkl/logkit/logger.h"
#include "mgkl/logkit/backend/rotating_file_backend.h"
#include "mgkl/logkit/backend/stream_backend.h"
#include "mgkl/logkit/testing/recording_backend.h"
#include "mgkl/logkit/formatter/text_formatter.h"

namespace {

using mgkl::logkit::AsyncBackend;
using mgkl::logkit::CallbackBackend;
using mgkl::logkit::CreateDefaultLogger;
using mgkl::logkit::FanoutBackend;
using mgkl::logkit::FilterBackend;
using mgkl::logkit::Level;
using mgkl::logkit::LogBackend;
using mgkl::logkit::Logger;
using mgkl::logkit::LoggerConfig;
using mgkl::logkit::LogManager;
using mgkl::logkit::LogRecord;
using mgkl::logkit::ParseLevel;
using mgkl::logkit::RecordingBackend;
using mgkl::logkit::RotatingFileBackend;
using mgkl::logkit::SourceLocation;
using mgkl::logkit::StreamBackend;
using mgkl::logkit::TextFormatter;
using mgkl::logkit::ToString;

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

int NextValue(int* counter) {
  ++(*counter);
  return *counter;
}

void TestLevelParsing() {
  MGKL_LOGKIT_TEST_CHECK(std::string_view(ToString(Level::kInfo)) == "INFO");
  MGKL_LOGKIT_TEST_CHECK(ParseLevel("debug") == Level::kDebug);
  MGKL_LOGKIT_TEST_CHECK(ParseLevel("WARNING") == Level::kWarn);
  MGKL_LOGKIT_TEST_CHECK(ParseLevel("fatal") == Level::kCritical);
  MGKL_LOGKIT_TEST_CHECK(!ParseLevel("verbose").has_value());
}

void TestLoggerFilteringAndFields() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger("net.http", Level::kWarn, backend);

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
  MGKL_LOGKIT_TEST_CHECK(records[0].logger_name == "net.http");
  MGKL_LOGKIT_TEST_CHECK(records[0].location.line > 0);
  MGKL_LOGKIT_TEST_CHECK(std::string_view(records[0].location.function) ==
                  "TestLoggerFilteringAndFields");
  MGKL_LOGKIT_TEST_CHECK(records[0].thread_id == std::this_thread::get_id());
  MGKL_LOGKIT_TEST_CHECK(records[0].timestamp.time_since_epoch().count() > 0);
  MGKL_LOGKIT_TEST_CHECK(records[1].level == Level::kError);
  MGKL_LOGKIT_TEST_CHECK(records[1].message == "error 5");
}

void TestLazyEvaluation() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger("lazy", Level::kInfo, backend);

  int evaluations = 0;
  MGKL_LOGKIT_DEBUG_TO(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  MGKL_LOGKIT_INFO_TO(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 1);
  MGKL_LOGKIT_TEST_CHECK(backend->Messages().size() == 1);
  MGKL_LOGKIT_TEST_CHECK(backend->Messages()[0] == "value=1");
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
  Logger logger("dynamic", Level::kError, backend);

  MGKL_LOGKIT_WARN_TO(logger, "warn");
  logger.SetLevel(Level::kDebug);
  MGKL_LOGKIT_DEBUG_TO(logger, "debug");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) MGKL_LOGKIT_TEST_CHECK(messages[0] == "debug");
}

void TestFanoutAndFilter() {
  auto first = std::make_shared<RecordingBackend>();
  auto second = std::make_shared<RecordingBackend>();
  auto filtered =
      std::make_shared<FilterBackend>(Level::kError, second);
  auto backend = std::make_shared<FanoutBackend>(
      std::vector<std::shared_ptr<LogBackend>>{first, filtered});
  Logger logger("fan", Level::kDebug, backend);

  MGKL_LOGKIT_INFO_TO(logger, "info");
  MGKL_LOGKIT_ERROR_TO(logger, "error");

  MGKL_LOGKIT_TEST_CHECK(first->Messages().size() == 2);
  MGKL_LOGKIT_TEST_CHECK(second->Messages().size() == 1);
  if (second->Messages().size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(second->Messages()[0] == "error");
  }
}

void TestCallbackBackend() {
  int calls = 0;
  std::string last_message;
  auto backend = std::make_shared<CallbackBackend>(
      [&calls, &last_message](const LogRecord& record) {
        ++calls;
        last_message = record.message;
      });
  Logger logger("callback", Level::kInfo, backend);

  MGKL_LOGKIT_INFO_TO(logger, "hello {}", "world");

  MGKL_LOGKIT_TEST_CHECK(calls == 1);
  MGKL_LOGKIT_TEST_CHECK(last_message == "hello world");
}

void TestTextFormatter() {
  LogRecord record;
  record.level = Level::kWarn;
  record.timestamp = std::chrono::system_clock::now();
  record.location = SourceLocation{"/tmp/dir/example.cc", 42, "Func"};
  record.logger_name = "net.http";
  record.thread_id = std::this_thread::get_id();
  record.message = "hello";

  const std::string plain = TextFormatter(false).Format(record);
  MGKL_LOGKIT_TEST_CHECK(plain.find("[WARN]") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(plain.find("[net.http]") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(plain.find("[example.cc:42]") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(plain.find("hello") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(plain.find("\x1b[") == std::string::npos);

  const std::string colored = TextFormatter(true).Format(record);
  MGKL_LOGKIT_TEST_CHECK(colored.find("\x1b[") != std::string::npos);

  record.logger_name.clear();
  const std::string unnamed = TextFormatter(false).Format(record);
  MGKL_LOGKIT_TEST_CHECK(unnamed.find("[WARN] [example.cc:42]") !=
                  std::string::npos);
}

void TestStreamBackend() {
  FILE* stream = std::tmpfile();
  MGKL_LOGKIT_TEST_CHECK(stream != nullptr);
  if (stream == nullptr) return;

  auto backend = std::make_shared<StreamBackend>(
      stream, std::make_shared<TextFormatter>(false));
  Logger logger("stream", Level::kInfo, backend);
  MGKL_LOGKIT_INFO_TO(logger, "stream message {}", 7);
  backend->Flush();

  std::rewind(stream);
  char buffer[512] = {};
  const std::size_t read = std::fread(buffer, 1, sizeof(buffer) - 1, stream);
  const std::string output(buffer, read);
  std::fclose(stream);

  MGKL_LOGKIT_TEST_CHECK(output.find("stream message 7") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(!output.empty() && output.back() == '\n');
}

void TestRotatingFileBackend() {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "mgkl_logkit_test_rotating";
  std::error_code error;
  std::filesystem::remove_all(dir, error);
  std::filesystem::create_directories(dir, error);
  const std::filesystem::path path = dir / "app.log";

  {
    auto backend = std::make_shared<RotatingFileBackend>(
        path, 80, 2, std::make_shared<TextFormatter>(false));
    Logger logger("rot", Level::kInfo, backend);
    for (int i = 0; i < 20; ++i) {
      MGKL_LOGKIT_INFO_TO(logger, "message number {:02d} with padding", i);
    }
    backend->Flush();
  }

  MGKL_LOGKIT_TEST_CHECK(std::filesystem::exists(path));
  MGKL_LOGKIT_TEST_CHECK(std::filesystem::exists(path.string() + ".1"));
  MGKL_LOGKIT_TEST_CHECK(std::filesystem::exists(path.string() + ".2"));
  MGKL_LOGKIT_TEST_CHECK(!std::filesystem::exists(path.string() + ".3"));

  std::string content;
  {
    std::ifstream in(path);
    content.assign((std::istreambuf_iterator<char>(in)),
                   std::istreambuf_iterator<char>());
  }
  MGKL_LOGKIT_TEST_CHECK(content.find("message number 19") !=
                         std::string::npos);
  std::filesystem::remove_all(dir, error);
}

void TestAsyncBackend() {
  auto inner = std::make_shared<RecordingBackend>();
  auto backend = std::make_shared<AsyncBackend>(inner, 1024);
  Logger logger("async", Level::kTrace, backend);

  for (int i = 0; i < 500; ++i) {
    MGKL_LOGKIT_INFO_TO(logger, "async {}", i);
  }
  backend->Flush();

  const std::vector<std::string> messages = inner->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 500);
  if (messages.size() == 500) {
    MGKL_LOGKIT_TEST_CHECK(messages.front() == "async 0");
    MGKL_LOGKIT_TEST_CHECK(messages.back() == "async 499");
  }
  MGKL_LOGKIT_TEST_CHECK(backend->DroppedCount() == 0);
}

void TestAsyncBackendDropsWhenFull() {
  std::mutex gate;
  std::condition_variable gate_cv;
  bool entered = false;
  bool release = false;

  auto slow = std::make_shared<CallbackBackend>(
      [&gate, &gate_cv, &entered, &release](const LogRecord&) {
        std::unique_lock<std::mutex> lock(gate);
        entered = true;
        gate_cv.notify_all();
        gate_cv.wait(lock, [&release] { return release; });
      });
  auto backend = std::make_shared<AsyncBackend>(slow, 2);
  Logger logger("async", Level::kInfo, backend);

  MGKL_LOGKIT_INFO_TO(logger, "first");
  {
    std::unique_lock<std::mutex> lock(gate);
    gate_cv.wait(lock, [&entered] { return entered; });
  }

  MGKL_LOGKIT_INFO_TO(logger, "second");
  MGKL_LOGKIT_INFO_TO(logger, "third");
  MGKL_LOGKIT_INFO_TO(logger, "fourth");
  MGKL_LOGKIT_TEST_CHECK(backend->DroppedCount() == 1);

  {
    std::lock_guard<std::mutex> lock(gate);
    release = true;
  }
  gate_cv.notify_all();
  backend->Flush();
}

void TestDefaultLoggerWithFile() {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "mgkl_logkit_test_default";
  std::error_code error;
  std::filesystem::remove_all(dir, error);
  std::filesystem::create_directories(dir, error);
  const std::filesystem::path path = dir / "default.log";

  {
    LoggerConfig config;
    config.level = Level::kDebug;
    config.console = false;
    config.file = path;
    config.max_file_bytes = 4096;
    config.max_files = 1;
    config.async = true;
    Logger logger = CreateDefaultLogger(config);
    MGKL_LOGKIT_DEBUG_TO(logger, "default logger {}", 42);
    logger.Flush();
  }

  std::string content;
  {
    std::ifstream in(path);
    content.assign((std::istreambuf_iterator<char>(in)),
                   std::istreambuf_iterator<char>());
  }
  MGKL_LOGKIT_TEST_CHECK(content.find("default logger 42") !=
                         std::string::npos);
  std::filesystem::remove_all(dir, error);
}

void TestConcurrentLogging() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger("mt", Level::kInfo, backend);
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

  MGKL_LOGKIT_TEST_CHECK(backend->Records().size() == kThreads * kPerThread);
}

void TestLogManager() {
  auto backend = std::make_shared<RecordingBackend>();
  LogManager::SetDefault(Logger("", Level::kInfo, backend));

  MGKL_LOGKIT_INFO("default {}", 1);
  Logger named = LogManager::Get("net.http");
  MGKL_LOGKIT_TEST_CHECK(named.Name() == "net.http");
  MGKL_LOGKIT_INFO_TO(named, "named {}", 2);

  Logger named_again = LogManager::Get("net.http");
  named.SetLevel(Level::kError);
  MGKL_LOGKIT_INFO_TO(named_again, "filtered");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 2);
  if (messages.size() == 2) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "default 1");
    MGKL_LOGKIT_TEST_CHECK(messages[1] == "named 2");
  }

  LogManager::Shutdown();
  Logger rebuilt = LogManager::Default();
  MGKL_LOGKIT_TEST_CHECK(static_cast<bool>(rebuilt));
  LogManager::Shutdown();
}

}  // namespace

int main() {
  TestLevelParsing();
  TestLoggerFilteringAndFields();
  TestLazyEvaluation();
  TestNullLogger();
  TestSetLevel();
  TestFanoutAndFilter();
  TestCallbackBackend();
  TestTextFormatter();
  TestStreamBackend();
  TestRotatingFileBackend();
  TestAsyncBackend();
  TestAsyncBackendDropsWhenFull();
  TestDefaultLoggerWithFile();
  TestConcurrentLogging();
  TestLogManager();

  std::cout << State().checks << " checks, " << State().failures
            << " failures\n";
  return State().failures == 0 ? 0 : 1;
}
