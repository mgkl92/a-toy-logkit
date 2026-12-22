#include "mgkl/logkit/backend/default_backend.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

#include "mgkl/logkit/logkit.h"

namespace {

int checks = 0;
int failures = 0;

#define MGKL_LOGKIT_TEST_CHECK(condition)                    \
  do {                                                       \
    ++checks;                                                \
    if (!(condition)) {                                      \
      ++failures;                                            \
      std::cerr << __FILE__ << ":" << __LINE__               \
                << ": check failed: " << #condition << "\n"; \
    }                                                        \
  } while (0)

using mgkl::logkit::DefaultConfig;
using mgkl::logkit::Level;
using mgkl::logkit::LoggerFactory;

void TestFileBackend() {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "mgkl_logkit_test_default";
  std::error_code error;
  std::filesystem::remove_all(dir, error);
  std::filesystem::create_directories(dir, error);
  const std::filesystem::path path = dir / "app.log";

  {
    DefaultConfig config;
    config.level = Level::kDebug;
    config.console = false;
    config.file = path;
    auto logger = LoggerFactory<DefaultConfig>::Create(config);
    MGKL_LOGKIT_TEST_CHECK(logger.has_value());
    if (logger) {
      LOG_DEBUG(*logger, "file message {}", 42);
      logger->Close();
    }
  }

  std::string content;
  {
    std::ifstream in(path);
    content.assign((std::istreambuf_iterator<char>(in)),
                   std::istreambuf_iterator<char>());
  }
  MGKL_LOGKIT_TEST_CHECK(content.find("[DEBUG]") != std::string::npos);
  MGKL_LOGKIT_TEST_CHECK(content.find("file message 42") != std::string::npos);
  std::filesystem::remove_all(dir, error);
}

void TestInvalidConfig() {
  DefaultConfig config;
  config.console = false;
  auto logger = LoggerFactory<DefaultConfig>::Create(config);
  MGKL_LOGKIT_TEST_CHECK(!logger.has_value());
}

}  // namespace

int main() {
  TestFileBackend();
  TestInvalidConfig();

  std::cout << checks << " checks, " << failures << " failures\n";
  return failures == 0 ? 0 : 1;
}
