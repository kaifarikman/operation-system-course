#pragma once

#include <cstddef>

#include "ipc/file_descriptor.hpp"

namespace bullscows {

class MappedRegion {
 public:
  MappedRegion(const FileDescriptor& file, std::size_t size);
  MappedRegion(MappedRegion&& other) noexcept;
  MappedRegion& operator=(MappedRegion&&) = delete;
  ~MappedRegion();

  void* address() const { return address_; }

 private:
  void* address_;
  std::size_t size_;
};

}
