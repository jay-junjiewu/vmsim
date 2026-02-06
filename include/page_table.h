#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "common.h"
#include "config.h"

namespace vmsim {

// page table entry
struct Pte {
  bool valid = false; // is virtual page currently mapped to a physical frame?
  Pfn pfn = 0;
  bool dirty = false; // page was written to?
  bool referenced = false; // page was accessed recently
  bool swapped = false; // page is not in RAM but exists in swap?
  std::uint32_t swap_slot = 0; // which slot on swap holds the page
  Perms perms{}; // access permissions (read/write/execute)
};

class PageTable {
 public:
  // constructor
  explicit PageTable(PageTableConfig config);

  // lookup pte, don't allocate
  Pte* get_pte(Vpn vpn);
  // lookup pte and allocate if missing
  Pte& get_or_create_pte(Vpn vpn);

  // returns capacities defined in config
  std::size_t l1_size() const;
  std::size_t l2_size() const;

 private:
  // return index given virtual page number
  std::size_t l1_index(Vpn vpn) const;
  std::size_t l2_index(Vpn vpn) const;

  PageTableConfig config_{};

  // vector of unique pointers which point to a vector of page table entries
  std::vector<std::unique_ptr<std::vector<Pte>>> l1_;
};

}  // namespace vmsim
