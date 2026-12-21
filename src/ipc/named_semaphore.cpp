#include "ipc/named_semaphore.hpp"

#include <fcntl.h>
#include <sys/stat.h>

#include <cerrno>
#include <utility>

#include "ipc/system_error.hpp"

namespace bullscows {

NamedSemaphore NamedSemaphore::create(const std::string& name) {
  if (::sem_unlink(name.c_str()) == -1 && errno != ENOENT) {
    throwSystemError("sem_unlink " + name);
  }
  sem_t* const handle = ::sem_open(name.c_str(), O_CREAT | O_EXCL, S_IRUSR | S_IWUSR, 0);
  if (handle == SEM_FAILED) {
    throwSystemError("sem_open " + name);
  }
  return NamedSemaphore(handle, name);
}

std::optional<NamedSemaphore> NamedSemaphore::open(const std::string& name) {
  sem_t* const handle = ::sem_open(name.c_str(), 0);
  if (handle == SEM_FAILED) {
    if (errno == ENOENT) {
      return std::nullopt;
    }
    throwSystemError("sem_open " + name);
  }
  return NamedSemaphore(handle, {});
}

NamedSemaphore::NamedSemaphore(sem_t* handle, std::string ownedName)
    : handle_(handle), ownedName_(std::move(ownedName)) {}

NamedSemaphore::NamedSemaphore(NamedSemaphore&& other) noexcept
    : handle_(std::exchange(other.handle_, nullptr)), ownedName_(std::move(other.ownedName_)) {}

NamedSemaphore::~NamedSemaphore() {
  if (handle_ == nullptr) {
    return;
  }
  ::sem_close(handle_);
  if (!ownedName_.empty()) {
    ::sem_unlink(ownedName_.c_str());
  }
}

void NamedSemaphore::post() const {
  if (::sem_post(handle_) == -1 && errno != EOVERFLOW) {
    throwSystemError("sem_post");
  }
}

void NamedSemaphore::wait() const {
  if (::sem_wait(handle_) == -1 && errno != EINTR) {
    throwSystemError("sem_wait");
  }
}

}
