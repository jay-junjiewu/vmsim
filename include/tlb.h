#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "common.h"
#include "config.h"

namespace vmsim {


struct TlbEntry {
  bool valid = false; // is this entry usable
  Pid pid = 0; // for ASID mode
  Vpn vpn = 0;
  Pfn pfn = 0;
  Perms perms{};
  Tick last_used = 0; // timestamp for LRU within a set
};

// set-associative TLB with optional ASID tagging and LRU replacement inside each set
class Tlb {
 public:
  explicit Tlb(const TlbConfig& config);

  // search the appropriate set
  std::optional<TlbEntry> lookup(Pid pid, Vpn vpn);
  // add/update, evict by LRU if needed
  void insert(Pid pid, Vpn vpn, Pfn pfn, const Perms& perms);
  // remove one translation
  void invalidate(Pid pid, Vpn vpn);
  // remove many translations
  void flush(Pid pid);

  bool enabled() const;

 private:
  std::size_t set_index(Vpn vpn) const; // which set index to use

  bool enable_ = false;

  // Address Space Identifier (ASID, VPN) -> (PFN, permissions) instead of VPN -> PFN
  bool asid_ = false;
  std::size_t assoc_ = 1; // number of ways per set
  std::size_t num_sets_ = 1;
  Tick tick_ = 0; // global TLB time counter
  std::vector<std::vector<TlbEntry>> sets_; // num_sets_ sets, each is a vector of assoc_ entries
};

}  // namespace vmsim
