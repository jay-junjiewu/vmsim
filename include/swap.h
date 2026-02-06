#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "common.h"

namespace vmsim {

using SwapSlot = std::uint32_t;

class SwapManager {
 public:
  explicit SwapManager(bool enabled);

  bool enabled() const;

  // swap out to disk
  std::optional<SwapSlot> write_page(Pid pid, Vpn vpn);
  // swap in to RAM
  void read_page(SwapSlot slot);

  // statistics
  std::uint64_t reads() const;
  std::uint64_t writes() const;

 private:
  struct SlotInfo {
    bool used = false; // slot contains something?
    Pid pid = 0;
    Vpn vpn = 0;
  };

  bool enabled_ = false; // whether swapping is turned on
  std::vector<SlotInfo> slots_; // vector of swap slots
  std::uint64_t reads_ = 0;
  std::uint64_t writes_ = 0;
};

}  // namespace vmsim
