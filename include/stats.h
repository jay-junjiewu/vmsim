#pragma once

#include <cstdint>
#include <string>

namespace vmsim {

struct Stats {
  std::uint64_t accesses = 0;
  std::uint64_t tlb_hits = 0;
  std::uint64_t tlb_misses = 0;
  std::uint64_t page_faults = 0;
  std::uint64_t evictions = 0;
  std::uint64_t writebacks = 0;
  std::uint64_t swap_ins = 0;
  std::uint64_t swap_outs = 0;
  std::uint64_t page_walks = 0;
  std::uint64_t cycles = 0;
  std::uint64_t cycles_tlb = 0;
  std::uint64_t cycles_walk = 0;
  std::uint64_t cycles_fault = 0;
  std::uint64_t cycles_disk_read = 0;
  std::uint64_t cycles_disk_write = 0;

  void add_cycles(std::uint64_t value);
  void add_tlb_cycles(std::uint64_t value);
  void add_walk_cycles(std::uint64_t value);
  void add_fault_cycles(std::uint64_t value);
  void add_disk_read_cycles(std::uint64_t value);
  void add_disk_write_cycles(std::uint64_t value);

  double tlb_hit_rate() const;
  double page_fault_rate() const;
  double amat() const;

  std::string summary() const;
};

}  // namespace vmsim
