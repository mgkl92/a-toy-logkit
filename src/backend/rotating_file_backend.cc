#include "mgkl/logkit/backend/rotating_file_backend.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <utility>

namespace mgkl::logkit {

RotatingFileBackend::RotatingFileBackend(std::filesystem::path path,
                                         std::size_t max_bytes, int max_files,
                                         std::shared_ptr<Formatter> formatter)
    : path_(std::move(path)),
      max_bytes_(max_bytes),
      max_files_(max_files < 0 ? 0 : max_files),
      formatter_(std::move(formatter)) {}

std::filesystem::path RotatingFileBackend::BackupPath(int index) const {
  return std::filesystem::path(path_.string() + "." +
                               std::to_string(index));
}

void RotatingFileBackend::OpenLocked() {
  file_.clear();
  file_.open(path_, std::ios::binary | std::ios::app);
  if (!file_.is_open()) {
    current_size_ = 0;
    return;
  }
  std::error_code error;
  const auto size = std::filesystem::file_size(path_, error);
  current_size_ = error ? 0 : static_cast<std::size_t>(size);
}

void RotatingFileBackend::RotateLocked() {
  file_.close();
  file_.clear();
  std::error_code error;
  if (max_files_ > 0) {
    std::filesystem::remove(BackupPath(max_files_), error);
    for (int i = max_files_ - 1; i >= 1; --i) {
      const std::filesystem::path from = BackupPath(i);
      const std::filesystem::path to = BackupPath(i + 1);
      if (std::filesystem::exists(from, error)) {
        std::filesystem::rename(from, to, error);
      }
    }
    if (std::filesystem::exists(path_, error)) {
      std::filesystem::rename(path_, BackupPath(1), error);
    }
  } else {
    std::filesystem::remove(path_, error);
  }
  OpenLocked();
}

void RotatingFileBackend::Write(const LogRecord& record) {
  if (!formatter_) return;
  std::string line = formatter_->Format(record);
  line.push_back('\n');

  std::lock_guard<std::mutex> lock(mutex_);
  if (!file_.is_open()) OpenLocked();
  if (!file_.is_open()) {
    std::fwrite(line.data(), 1, line.size(), stderr);
    return;
  }
  if (max_bytes_ > 0 && current_size_ > 0 &&
      current_size_ + line.size() > max_bytes_) {
    RotateLocked();
    if (!file_.is_open()) {
      std::fwrite(line.data(), 1, line.size(), stderr);
      return;
    }
  }
  file_.write(line.data(), static_cast<std::streamsize>(line.size()));
  current_size_ += line.size();
  if (record.level >= Level::kWarn) file_.flush();
}

void RotatingFileBackend::Flush() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (file_.is_open()) file_.flush();
}

}  // namespace mgkl::logkit
