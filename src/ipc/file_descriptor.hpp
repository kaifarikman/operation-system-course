#pragma once

#include <sys/types.h>

#include <filesystem>
#include <optional>

namespace bullscows {

struct FileIdentity {
  dev_t device;
  ino_t inode;

  bool operator==(const FileIdentity&) const = default;
};

class FileDescriptor {
 public:
  static std::optional<FileDescriptor> open(const std::filesystem::path& path, int flags);

  FileDescriptor(FileDescriptor&& other) noexcept;
  FileDescriptor& operator=(FileDescriptor&&) = delete;
  ~FileDescriptor();

  int get() const { return descriptor_; }
  off_t size() const;
  void resize(off_t size) const;
  FileIdentity identity() const;

  bool tryLockByte(off_t offset) const;
  void unlockByte(off_t offset) const;
  bool isByteLockedByOther(off_t offset) const;

 private:
  explicit FileDescriptor(int descriptor) : descriptor_(descriptor) {}

  int descriptor_;
};

std::optional<FileIdentity> identityOf(const std::filesystem::path& path);

}
