#pragma once

#include <semaphore.h>

#include <optional>
#include <string>

namespace bullscows {

class NamedSemaphore {
 public:
  static NamedSemaphore create(const std::string& name);
  static std::optional<NamedSemaphore> open(const std::string& name);

  NamedSemaphore(NamedSemaphore&& other) noexcept;
  NamedSemaphore& operator=(NamedSemaphore&&) = delete;
  ~NamedSemaphore();

  void post() const;
  void wait() const;

 private:
  NamedSemaphore(sem_t* handle, std::string ownedName);

  sem_t* handle_;
  std::string ownedName_;
};

}
