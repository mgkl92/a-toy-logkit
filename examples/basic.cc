#include <utility>

#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

class Server {
 public:
  explicit Server(mgkl::logkit::Logger logger) : logger_(std::move(logger)) {}

  void Start() {
    MGKL_LOGKIT_INFO_TO(logger_, "server started on port {}", 8080);
    MGKL_LOGKIT_DEBUG_TO(logger_, "connected: {}", "127.0.0.1");
    MGKL_LOGKIT_WARN_TO(logger_, "slow request: {} ms", 120);
  }

 private:
  mgkl::logkit::Logger logger_;
};

int main() {
  mgkl::logkit::LoggerConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "mgkl_logkit_example.log";

  mgkl::logkit::Logger logger =
      mgkl::logkit::CreateDefaultLogger(config);
  Server server(logger);
  server.Start();
  logger.Flush();
  return 0;
}
