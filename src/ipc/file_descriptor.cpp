#include "ipc/file_descriptor.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <utility>

#include "ipc/system_error.hpp"

namespace bullscows {
namespace {

constexpr mode_t kOwnerReadWrite = S_IRUSR | S_IWUSR;

struct flock byteRange(short type, off_t offset) {
  struct flock range {};
  range.l_type = type;
  range.l_whence = SEEK_SET;
  range.l_start = offset;
  range.l_len = 1;
  return range;
}

}

std::optional<FileDescriptor> FileDescriptor::open(const std::filesystem::path& path, int flags) {
  const int descriptor = ::open(path.c_str(), flags | O_CLOEXEC | O_NOFOLLOW, kOwnerReadWrite);
  if (descriptor == -1) {
    if (errno == ENOENT) {
      return std::nullopt;
    }
    throwSystemError("open " + path.string());
  }
  return FileDescriptor(descriptor);
}

FileDescriptor::FileDescriptor(FileDescriptor&& other) noexcept
    : descriptor_(std::exchange(other.descriptor_, -1)) {}

FileDescriptor::~FileDescriptor() {
  if (descriptor_ != -1) {
    ::close(descriptor_);
  }
}

off_t FileDescriptor::size() const {
  struct stat status {};
  if (::fstat(descriptor_, &status) == -1) {
    throwSystemError("fstat");
  }
  return status.st_size;
}

void FileDescriptor::resize(off_t size) const {
  if (::ftruncate(descriptor_, size) == -1) {
    throwSystemError("ftruncate");
  }
}

FileIdentity FileDescriptor::identity() const {
  struct stat status {};
  if (::fstat(descriptor_, &status) == -1) {
    throwSystemError("fstat");
  }
  return {status.st_dev, status.st_ino};
}

bool FileDescriptor::tryLockByte(off_t offset) const {
  struct flock range = byteRange(F_WRLCK, offset);
  if (::fcntl(descriptor_, F_SETLK, &range) == 0) {
    return true;
  }
  if (errno != EACCES && errno != EAGAIN) {
    throwSystemError("fcntl F_SETLK");
  }
  return false;
}

void FileDescriptor::unlockByte(off_t offset) const {
  struct flock range = byteRange(F_UNLCK, offset);
  if (::fcntl(descriptor_, F_SETLK, &range) == -1) {
    throwSystemError("fcntl F_SETLK");
  }
}

bool FileDescriptor::isByteLockedByOther(off_t offset) const {
  struct flock range = byteRange(F_WRLCK, offset);
  if (::fcntl(descriptor_, F_GETLK, &range) == -1) {
    throwSystemError("fcntl F_GETLK");
  }
  return range.l_type != F_UNLCK;
}

std::optional<FileIdentity> identityOf(const std::filesystem::path& path) {
  struct stat status {};
  if (::lstat(path.c_str(), &status) == -1) {
    if (errno == ENOENT) {
      return std::nullopt;
    }
    throwSystemError("lstat " + path.string());
  }
  return FileIdentity{status.st_dev, status.st_ino};
}

}
