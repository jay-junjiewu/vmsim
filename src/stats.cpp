#include "stats.h"

#include <iomanip>
#include <sstream>

namespace vmsim {

void Stats::add_cycles(std::uint64_t value) {
  cycles += value;
}

void Stats::add_tlb_cycles(std::uint64_t value) {
  cycles_tlb += value;
  add_cycles(value);
}

void Stats::add_walk_cycles(std::uint64_t value) {
  cycles_walk += value;
  add_cycles(value);
}

void Stats::add_fault_cycles(std::uint64_t value) {
  cycles_fault += value;
  add_cycles(value);
}

void Stats::add_disk_read_cycles(std::uint64_t value) {
  cycles_disk_read += value;
  add_cycles(value);
}

void Stats::add_disk_write_cycles(std::uint64_t value) {
  cycles_disk_write += value;
  add_cycles(value);
}

double Stats::tlb_hit_rate() const {
  const auto total = tlb_hits + tlb_misses;
  if (total == 0) {
    return 0.0;
  }
  return static_cast<double>(tlb_hits) / static_cast<double>(total);
}

double Stats::page_fault_rate() const {
  if (accesses == 0) {
    return 0.0;
  }
  return static_cast<double>(page_faults) / static_cast<double>(accesses);
}

double Stats::amat() const {
  if (accesses == 0) {
    return 0.0;
  }
  return static_cast<double>(cycles) / static_cast<double>(accesses);
}

std::string Stats::summary() const {
  std::ostringstream out;
  out << "Accesses: " << accesses << '\n';
  out << "TLB hits: " << tlb_hits << '\n';
  out << "TLB misses: " << tlb_misses << '\n';
  out << "TLB hit rate: " << std::fixed << std::setprecision(4) << tlb_hit_rate() << '\n';
  out << "Page faults: " << page_faults << '\n';
  out << "Page fault rate: " << std::fixed << std::setprecision(4) << page_fault_rate() << '\n';
  out << "Evictions: " << evictions << '\n';
  out << "Writebacks: " << writebacks << '\n';
  out << "Swap ins: " << swap_ins << '\n';
  out << "Swap outs: " << swap_outs << '\n';
  out << "Page walks: " << page_walks << '\n';
  out << "Cycles: " << cycles << '\n';
  out << "Cycles (TLB): " << cycles_tlb << '\n';
  out << "Cycles (walk): " << cycles_walk << '\n';
  out << "Cycles (fault): " << cycles_fault << '\n';
  out << "Cycles (disk read): " << cycles_disk_read << '\n';
  out << "Cycles (disk write): " << cycles_disk_write << '\n';
  out << "AMAT: " << std::fixed << std::setprecision(2) << amat() << '\n';
  return out.str();
}

}  // namespace vmsim
