#include "frames.h"

#include <stdexcept>

namespace vmsim {

FrameAllocator::FrameAllocator(std::size_t num_frames, ReplacementPolicy& policy)
    : frames_(num_frames), policy_(policy) {}

std::optional<Pfn> FrameAllocator::alloc_free_frame() {
  // linear search in frames vector
  for (std::size_t idx = 0; idx < frames_.size(); ++idx) {
    if (!frames_[idx].used) {
      return static_cast<Pfn>(idx);
    }
  }
  return std::nullopt;
}

Pfn FrameAllocator::pick_victim() {
  return policy_.pick_victim();
}

void FrameAllocator::map_frame(Pfn pfn, Pid pid, Vpn vpn, bool dirty) {
  auto& entry = info(pfn);
  entry.used = true;
  entry.pid = pid;
  entry.vpn = vpn;
  entry.dirty = dirty;
  entry.referenced = true;
  policy_.on_map(pfn);
}

void FrameAllocator::unmap_frame(Pfn pfn) {
  auto& entry = info(pfn);
  entry.used = false;
  entry.dirty = false;
  entry.referenced = false;
  policy_.on_unmap(pfn);
}

void FrameAllocator::on_access(Pfn pfn) {
  auto& entry = info(pfn);
  entry.referenced = true;
  policy_.on_access(pfn);
}

FrameInfo& FrameAllocator::info(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= frames_.size()) {
    throw std::out_of_range("frame index out of range");
  }
  return frames_.at(index);
}

const FrameInfo& FrameAllocator::info(Pfn pfn) const {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= frames_.size()) {
    throw std::out_of_range("frame index out of range");
  }
  return frames_.at(index);
}

std::size_t FrameAllocator::size() const {
  return frames_.size();
}

bool FrameAllocator::has_free() const {
  for (const auto& frame : frames_) {
    if (!frame.used) {
      return true;
    }
  }
  return false;
}

}  // namespace vmsim
