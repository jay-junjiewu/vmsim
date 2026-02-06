#include "replacement.h"

#include <stdexcept>

namespace vmsim {

ClockReplacement::ClockReplacement(std::size_t num_frames)
    : active_(num_frames, false), referenced_(num_frames, false) {}

void ClockReplacement::on_access(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  if (active_[index]) {
    referenced_[index] = true;
  }
}

void ClockReplacement::on_map(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = true;
  referenced_[index] = true;
}

void ClockReplacement::on_unmap(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = false;
  referenced_[index] = false;
}

Pfn ClockReplacement::pick_victim() {
  if (active_.empty()) {
    throw std::runtime_error("Clock: no frames configured");
  }

  const auto total_slots = active_.size();
  const auto max_scans = total_slots * 2U;

  for (std::size_t scans = 0; scans < max_scans; ++scans) {
    if (hand_ >= total_slots) {
      hand_ = 0;
    }

    if (!active_[hand_]) {
      ++hand_;
      continue;
    }

    if (referenced_[hand_]) {
      referenced_[hand_] = false;
      ++hand_;
      continue;
    }

    const auto victim = static_cast<Pfn>(hand_);
    ++hand_;
    return victim;
  }

  throw std::runtime_error("Clock: no active frames to evict");
}

}  // namespace vmsim
