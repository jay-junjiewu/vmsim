#include "swap.h"

namespace vmsim {

SwapManager::SwapManager(bool enabled) : enabled_(enabled) {}

bool SwapManager::enabled() const {
  return enabled_;
}

std::optional<SwapSlot> SwapManager::write_page(Pid pid, Vpn vpn) {
  if (!enabled_) {
    return std::nullopt;
  }
  // tries to find a free slot
  for (std::size_t idx = 0; idx < slots_.size(); ++idx) {
    if (!slots_[idx].used) {
      slots_[idx].used = true;
      slots_[idx].pid = pid;
      slots_[idx].vpn = vpn;
      ++writes_;
      return static_cast<SwapSlot>(idx);
    }
  }

  // if none are free, add a new slot
  slots_.push_back({true, pid, vpn});
  ++writes_;
  return static_cast<SwapSlot>(slots_.size() - 1U);
}

void SwapManager::read_page([[maybe_unused]] SwapSlot slot) {
  if (!enabled_) {
    return;
  }
  const auto index = static_cast<std::size_t>(slot);
  if (index < slots_.size() && slots_[index].used) {
    slots_[index].used = false;
  }
  ++reads_;
}

std::uint64_t SwapManager::reads() const {
  return reads_;
}

std::uint64_t SwapManager::writes() const {
  return writes_;
}

}  // namespace vmsim
