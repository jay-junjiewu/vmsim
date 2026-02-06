#include "page_table.h"

#include <stdexcept>

namespace vmsim {

PageTable::PageTable(PageTableConfig config) : config_(config) {
  if (config_.l1_bits + config_.l2_bits == 0) {
    throw std::invalid_argument("page table bits must be non-zero");
  }
  const auto l1_size = static_cast<std::size_t>(1ULL << config_.l1_bits);
  l1_.resize(l1_size);
}

Pte* PageTable::get_pte(Vpn vpn) {
  const auto l1_idx = l1_index(vpn);
  if (l1_idx >= l1_.size()) {
    return nullptr;
  }
  auto& l2 = l1_.at(l1_idx);
  if (!l2) {
    return nullptr; // L2 table not allocated
  }
  const auto l2_idx = l2_index(vpn);
  return &l2->at(l2_idx);
}

Pte& PageTable::get_or_create_pte(Vpn vpn) {
  const auto l1_idx = l1_index(vpn);
  if (l1_idx >= l1_.size()) {
    throw std::out_of_range("VPN out of range for page table");
  }
  auto& l2 = l1_.at(l1_idx);
  if (!l2) {
    const auto l2_size = static_cast<std::size_t>(1ULL << config_.l2_bits);
    l2 = std::make_unique<std::vector<Pte>>(l2_size);
  }
  const auto l2_idx = l2_index(vpn);
  return l2->at(l2_idx);
}

std::size_t PageTable::l1_size() const {
  return l1_.size();
}

std::size_t PageTable::l2_size() const {
  return static_cast<std::size_t>(1ULL << config_.l2_bits);
}

std::size_t PageTable::l1_index(Vpn vpn) const {
  const auto l2_bits = config_.l2_bits;
  const auto l1_mask = static_cast<std::size_t>((1ULL << config_.l1_bits) - 1ULL);
  return static_cast<std::size_t>((vpn >> l2_bits) & static_cast<Vpn>(l1_mask));
}

std::size_t PageTable::l2_index(Vpn vpn) const {
  const auto l2_mask = static_cast<std::size_t>((1ULL << config_.l2_bits) - 1ULL);
  return static_cast<std::size_t>(vpn & static_cast<Vpn>(l2_mask));
}

}  // namespace vmsim
