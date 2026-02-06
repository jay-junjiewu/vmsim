#include "replacement.h"

#include <limits>
#include <optional>
#include <stdexcept>

namespace vmsim {

AgingReplacement::AgingReplacement(std::size_t num_frames, std::uint32_t interval)
    : active_(num_frames, false),
      referenced_(num_frames, false),
      counters_(num_frames, 0),
      interval_(interval == 0 ? 1U : interval) {}

void AgingReplacement::on_access(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  if (!active_[index]) {
    return;
  }
  referenced_[index] = true;
  ++accesses_;
  if (accesses_ % interval_ == 0U) {
    decay();
  }
}

void AgingReplacement::on_map(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = true;
  referenced_[index] = true;
  counters_[index] = 0;
  ++accesses_;
  if (accesses_ % interval_ == 0U) {
    decay();
  }
}

void AgingReplacement::on_unmap(Pfn pfn) {
  const auto index = static_cast<std::size_t>(pfn);
  if (index >= active_.size()) {
    return;
  }
  active_[index] = false;
  referenced_[index] = false;
  counters_[index] = 0;
}

Pfn AgingReplacement::pick_victim() {
  // ensure counters are up to date so we don't evict a hot page.
  decay();

  std::uint32_t best = std::numeric_limits<std::uint32_t>::max();
  std::optional<Pfn> victim;

  for (std::size_t i = 0; i < active_.size(); ++i) {
    if (!active_[i]) {
      continue;
    }
    const auto score = static_cast<std::uint32_t>(counters_[i]);
    if (score < best) {
      best = score;
      victim = static_cast<Pfn>(i);
    }
  }

  if (!victim.has_value()) {
    throw std::runtime_error("Aging: no active frames to evict");
  }
  return victim.value();
}

void AgingReplacement::decay() {
  for (std::size_t i = 0; i < active_.size(); ++i) {
    if (!active_[i]) {
      continue;
    }
    const auto msb = referenced_[i] ? static_cast<std::uint8_t>(0x80) : static_cast<std::uint8_t>(0);
    counters_[i] = static_cast<std::uint8_t>((counters_[i] >> 1U) | msb);
    referenced_[i] = false;
  }
}

}  // namespace vmsim
