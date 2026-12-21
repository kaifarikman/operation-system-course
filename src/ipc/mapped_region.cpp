#include "ipc/mapped_region.hpp"

#include <sys/mman.h>

#include <utility>

#include "ipc/system_error.hpp"

namespace bullscows {

MappedRegion::MappedRegion(const FileDescriptor& file, std::size_t size)
    : address_(::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, file.get(), 0)),
      size_(size) {
  if (address_ == MAP_FAILED) {
    throwSystemError("mmap");
  }
}

MappedRegion::MappedRegion(MappedRegion&& other) noexcept
    : address_(std::exchange(other.address_, nullptr)), size_(other.size_) {}

MappedRegion::~MappedRegion() {
  if (address_ != nullptr) {
    ::munmap(address_, size_);
  }
}

}
