#include "replacement.h"

#include <stdexcept>

namespace vmsim {

FifoReplacement::FifoReplacement(std::size_t num_frames)
    : active_(num_frames, false) {
  queue_.reserve(num_frames);
}

void FifoReplacement::on_access([[maybe_unused]] Pfn pfn) {
  // FIFO does not update on access.
}

void FifoReplacement::on_map(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  if (!active_[index]) {
    active_[index] = true;
    queue_.push_back(pfn);
  }
}

void FifoReplacement::on_unmap(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = false;
}

Pfn FifoReplacement::pick_victim() {
  while (!queue_.empty()) {
    const auto pfn = queue_.front();
    queue_.erase(queue_.begin());
    const auto index = static_cast<std::size_t>(pfn);
    if (index < active_.size() && active_[index]) {
      return pfn;
    }
  }
  throw std::runtime_error("FIFO: no active frames to evict");
}

}  // namespace vmsim
