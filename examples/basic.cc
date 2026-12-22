#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::LoggerConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "mgkl_logkit_example.log";

  mgkl::logkit::SetDefaultLogger(
      mgkl::logkit::CreateDefaultLogger(config));

  MGKL_LOGKIT_INFO("server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG("connected: {}", "127.0.0.1");
  MGKL_LOGKIT_WARN("slow request: {} ms", 120);

  mgkl::logkit::DefaultLogger().Flush();
  return 0;
}
