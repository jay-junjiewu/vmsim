#include "vm_system.h"

#include <stdexcept>

namespace vmsim {
namespace {

bool is_power_of_two(std::size_t value) {
  return value != 0U && (value & (value - 1U)) == 0U;
}

std::size_t log2_pow2(std::size_t value) {
  std::size_t bits = 0;
  std::size_t current = 1;
  while (current < value) {
    current <<= 1U;
    ++bits;
  }
  return bits;
}

}  // namespace

VMSystem::VMSystem(VmConfig config)
    : config_(std::move(config)),
      policy_(make_replacement_policy(config_.policy, config_.frames)),
      frames_(config_.frames, *policy_),
      tlb_(config_.tlb),
      swap_(config_.swap) {
  if (!is_power_of_two(config_.pt.page_size)) {
    throw std::invalid_argument("page size must be a power of two");
  }
  offset_bits_ = log2_pow2(config_.pt.page_size);
}

AccessResult VMSystem::access(Pid pid, Op op, Vaddr vaddr) {
  AccessResult result{};
  ++stats_.accesses; // increments total number of simulated memory accesses

  const auto vpn = vpn_from_vaddr(vaddr);
  const auto offset = offset_from_vaddr(vaddr);

  // if the TLB does not support ASIDs (address-space identifiers)
  // then TLB entries can’t safely coexist for multiple processes
  // enforce flush on context switch
  if (tlb_.enabled() && !config_.tlb.asid) {
    if (!has_pid_) {
      current_pid_ = pid;
      has_pid_ = true;
    } else if (pid != current_pid_) {
      tlb_.flush(pid);
      current_pid_ = pid;
    }
  }

  if (tlb_.enabled()) {
    stats_.add_tlb_cycles(config_.costs.tlb_hit); // TLB access cost
    auto entry = tlb_.lookup(pid, vpn);
    // TLB hit
    if (entry) {
      ++stats_.tlb_hits;
      result.tlb_hit = true;

      // permission checking
      if (!allows(entry->perms, op)) {
        result.ok = false;
        result.permission_fault = true;
        return result;
      }

      // mark the page/frame dirty
      if (op == Op::Write) {
        frames_.info(entry->pfn).dirty = true;
        auto& space = address_space(pid);
        if (auto* pte = space.page_table.get_pte(vpn); pte != nullptr) {
          pte->dirty = true;
        }
      }

      // notify replacement policy / frame tracking that this PFN was accessed
      frames_.on_access(entry->pfn);

      // paddr = pfn * page_size + offset
      result.paddr = static_cast<Vaddr>(static_cast<std::uint64_t>(entry->pfn) *
                                            static_cast<std::uint64_t>(config_.pt.page_size) +
                                        static_cast<std::uint64_t>(offset));
      return result;
    }
    ++stats_.tlb_misses;
  }

  // page-table walk cost
  const std::size_t levels = (config_.pt.l1_bits > 0 ? 1U : 0U) + (config_.pt.l2_bits > 0 ? 1U : 0U);
  stats_.add_walk_cycles(config_.costs.page_walk * static_cast<std::uint64_t>(levels));
  ++stats_.page_walks;

  // get process address space for pid & tries to fetch the PTE for vpn
  auto& space = address_space(pid);
  auto* pte = space.page_table.get_pte(vpn);

  // PTE missing or invalid
  if (pte == nullptr || !pte->valid) {
    result.page_fault = true;
    ++stats_.page_faults;
    stats_.add_fault_cycles(config_.costs.page_fault);

    // ensures a PTE exists by creating one if needed
    auto& new_pte = space.page_table.get_or_create_pte(vpn);
    pte = &new_pte;

    // swap-in if the page was swapped out
    if (pte->swapped && swap_.enabled()) {
      swap_.read_page(pte->swap_slot);
      ++stats_.swap_ins;
      stats_.add_disk_read_cycles(config_.costs.disk_read);
      pte->swapped = false;
    }

    // get a physical frame: free or evict a victim
    Pfn pfn = 0;
    if (auto free_frame = frames_.alloc_free_frame(); free_frame.has_value()) {
      pfn = free_frame.value();
    } else {
      pfn = frames_.pick_victim();
      handle_eviction(pfn);
    }

    // install the mapping in the PTE and frame table
    pte->pfn = pfn;
    pte->valid = true;
    pte->dirty = (op == Op::Write);
    pte->referenced = true;

    frames_.map_frame(pfn, pid, vpn, pte->dirty);
  }

  // permission check
  if (!allows(pte->perms, op)) {
    result.ok = false;
    result.permission_fault = true;
    return result;
  }

  // mark dirty in both PTE and frame info
  if (op == Op::Write) {
    pte->dirty = true;
    frames_.info(pte->pfn).dirty = true;
  }
  pte->referenced = true;

  // update/insert into TLB if enabled
  if (tlb_.enabled()) {
    tlb_.insert(pid, vpn, pte->pfn, pte->perms);
  }

  // notify replacement policy / frame tracking that this PFN was accessed
  frames_.on_access(pte->pfn);

  // paddr = pfn * page_size + offset
  result.paddr = static_cast<Vaddr>(static_cast<std::uint64_t>(pte->pfn) *
                                        static_cast<std::uint64_t>(config_.pt.page_size) +
                                    static_cast<std::uint64_t>(offset));
  return result;
}

Stats& VMSystem::stats() {
  return stats_;
}

const Stats& VMSystem::stats() const {
  return stats_;
}

// makes sure a process has an address space, and returns it
// lookup or lazily create for per-PID memory state
VMSystem::AddressSpace& VMSystem::address_space(Pid pid) {
  auto found = spaces_.find(pid);
  if (found != spaces_.end()) {
    return found->second;
  }
  auto [insert_it, inserted] = spaces_.emplace(pid, AddressSpace{PageTable{config_.pt}});
  static_cast<void>(inserted);
  return insert_it->second;
}

std::size_t VMSystem::offset_bits() const {
  return offset_bits_;
}

Vpn VMSystem::vpn_from_vaddr(Vaddr vaddr) const {
  return static_cast<Vpn>(vaddr >> offset_bits());
}

Vaddr VMSystem::offset_from_vaddr(Vaddr vaddr) const {
  const auto mask = static_cast<Vaddr>(config_.pt.page_size - 1U);
  return static_cast<Vaddr>(vaddr & mask);
}

// when VM needs a physical frame and decides to evict the page currently living in that frame
void VMSystem::handle_eviction(Pfn victim) {
  // get frame metadata
  auto& frame = frames_.info(victim);
  if (!frame.used) {
    return;
  }

  ++stats_.evictions;

  // find the owning process's PTE
  auto& space = address_space(frame.pid);
  auto* pte = space.page_table.get_pte(frame.vpn);
  if (pte == nullptr) {
    frames_.unmap_frame(victim);
    return;
  }

  // decide if it needs to be written back
  const bool dirty = pte->dirty || frame.dirty;
  if (dirty) {
    ++stats_.writebacks;
    stats_.add_disk_write_cycles(config_.costs.disk_write);
    // write page to swap and remember where it went
    if (swap_.enabled()) {
      if (auto slot = swap_.write_page(frame.pid, frame.vpn); slot.has_value()) {
        pte->swap_slot = slot.value();
        pte->swapped = true;
        ++stats_.swap_outs;
      }
    }
  }

  // invalidate the PTE
  pte->valid = false;
  pte->dirty = false;
  pte->referenced = false;
  pte->pfn = 0;

  // invalidate TLB entry and free the frame
  tlb_.invalidate(frame.pid, frame.vpn);
  frames_.unmap_frame(victim);
}

}  // namespace vmsim
