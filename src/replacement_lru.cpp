#include "replacement.h"

#include <limits>
#include <optional>
#include <stdexcept>

namespace vmsim {

LruReplacement::LruReplacement(std::size_t num_frames)
    : active_(num_frames, false), last_used_(num_frames, 0) {}

void LruReplacement::on_access(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  if (!active_[index]) {
    return;
  }
  ++tick_;
  last_used_[index] = tick_;
}

void LruReplacement::on_map(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = true;
  ++tick_;
  last_used_[index] = tick_;
}

void LruReplacement::on_unmap(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = false;
  last_used_[index] = 0;
}

Pfn LruReplacement::pick_victim() {
  std::uint64_t best = std::numeric_limits<std::uint64_t>::max();
  std::optional<Pfn> victim;

  for (std::size_t i = 0; i < active_.size(); ++i) {
    if (!active_[i]) {
      continue;
    }
    const auto stamp = last_used_[i];
    if (stamp < best) {
      best = stamp;
      victim = static_cast<Pfn>(i);
    }
  }

  if (!victim.has_value()) {
    throw std::runtime_error("LRU: no active frames to evict");
  }
  return victim.value();
}

}  // namespace vmsim
