#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::Config config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "mgkl_logkit_example.log";

  mgkl::logkit::Logger logger;
  if (!logger.Init(config)) return 1;

  MGKL_LOGKIT_INFO_TO(logger, "server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG_TO(logger, "connected: {}", "127.0.0.1");
  MGKL_LOGKIT_WARN_TO(logger, "slow request: {} ms", 120);

  logger.Flush();
  logger.Shutdown();
  return 0;
}
