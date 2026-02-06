#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>

#include "common.h"
#include "config.h"
#include "frames.h"
#include "page_table.h"
#include "stats.h"
#include "swap.h"
#include "tlb.h"

namespace vmsim {

// returned by VMSystem::access(...) after simulating one memory access
struct AccessResult {
  bool ok = true;
  bool tlb_hit = false;
  bool page_fault = false;
  bool permission_fault = false;
  Vaddr paddr = 0; // resulting physical address
};

class VMSystem {
 public:
  explicit VMSystem(VmConfig config);

  // simulates one memory reference by a process (process id | read/write/execute | virtual address)
  AccessResult access(Pid pid, Op op, Vaddr vaddr);

  // reading/updating internal stats
  Stats& stats();
  const Stats& stats() const;

 private:
  // Pid maps to its own AddressSpace
  struct AddressSpace {
    PageTable page_table;
  };
  AddressSpace& address_space(Pid pid);
  std::unordered_map<Pid, AddressSpace> spaces_;

  // how many low bits are offset within a page
  std::size_t offset_bits() const;
  std::size_t offset_bits_ = 12;

  // extract the virtual page number from the virtual address
  Vpn vpn_from_vaddr(Vaddr vaddr) const;
  // extract the page offset from the virtual address
  Vaddr offset_from_vaddr(Vaddr vaddr) const;

  // free frame but physical memory is full, pick a victim physical frame number
  void handle_eviction(Pfn victim);

  // configuration parameters
  VmConfig config_{};

  // polymorphic replacement policy (FIFO/clock/LRU/aging)
  std::unique_ptr<ReplacementPolicy> policy_;

  // manages physical frames
  FrameAllocator frames_;

  // caches VPN -> PFN translations
  Tlb tlb_;

  // manages swapped-out pages
  SwapManager swap_;
  
  // counters for statistics
  Stats stats_{};
  
  // tracks the currently active PID for context switch
  Pid current_pid_ = 0;
  bool has_pid_ = false;
};

}  // namespace vmsim
