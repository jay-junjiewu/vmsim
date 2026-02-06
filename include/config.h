#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace vmsim {

struct CostModel {
  std::uint64_t tlb_hit = 1;
  std::uint64_t page_walk = 20;
  std::uint64_t page_fault = 10000;
  std::uint64_t disk_read = 100000;
  std::uint64_t disk_write = 100000;
};

// translation lookaside buffer configuration
struct TlbConfig {
  std::size_t entries = 64;
  std::size_t assoc = 4;
  bool enable = true;
  bool asid = false;
};

// 2-level page table layout
struct PageTableConfig {
  std::size_t page_size = 4096;
  std::size_t l1_bits = 10;
  std::size_t l2_bits = 10;
};

struct VmConfig {
  std::size_t frames = 256; // number of physical frames in RAM
  std::string policy = "lru"; // replacement policy
  bool swap = false; // whether pages can be stored on disk (swap space)
  CostModel costs{};
  TlbConfig tlb{};
  PageTableConfig pt{};
};

}  // namespace vmsim
