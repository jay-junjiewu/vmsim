#include "tlb.h"

#include <algorithm>

namespace vmsim {

Tlb::Tlb(const TlbConfig& config) {
  enable_ = config.enable;
  asid_ = config.asid;

  if (!enable_ || config.entries == 0 || config.assoc == 0) {
    enable_ = false;
    assoc_ = 1;
    num_sets_ = 1;
    return;
  }

  assoc_ = std::min(config.assoc, config.entries);
  if (config.entries % assoc_ != 0) {
    num_sets_ = 1;
    assoc_ = config.entries;
  } else {
    num_sets_ = config.entries / assoc_;
  }

  sets_.assign(num_sets_, std::vector<TlbEntry>(assoc_));
}

std::optional<TlbEntry> Tlb::lookup(Pid pid, Vpn vpn) {
  if (!enable_) {
    return std::nullopt;
  }

  const auto index = set_index(vpn);
  auto& set = sets_.at(index);
  for (auto& entry : set) {
    if (!entry.valid) {
      continue;
    }
    if (entry.vpn != vpn) {
      continue;
    }
    if (asid_ && entry.pid != pid) {
      continue;
    }
    ++tick_;
    entry.last_used = tick_;
    return entry;
  }
  ++tick_;
  return std::nullopt;
}

void Tlb::insert(Pid pid, Vpn vpn, Pfn pfn, const Perms& perms) {
  if (!enable_) {
    return;
  }

  const auto index = set_index(vpn);
  auto& set = sets_.at(index);

  for (auto& entry : set) {
    if (!entry.valid) {
      continue;
    }
    if (entry.vpn != vpn) {
      continue;
    }
    if (asid_ && entry.pid != pid) {
      continue;
    }
    ++tick_;
    entry.pid = pid;
    entry.vpn = vpn;
    entry.pfn = pfn;
    entry.perms = perms;
    entry.valid = true;
    entry.last_used = tick_;
    return;
  }

  auto invalid = std::find_if(set.begin(), set.end(), [](const TlbEntry& e) {
    return !e.valid;
  });

  if (invalid != set.end()) {
    ++tick_;
    invalid->pid = pid;
    invalid->vpn = vpn;
    invalid->pfn = pfn;
    invalid->perms = perms;
    invalid->valid = true;
    invalid->last_used = tick_;
    return;
  }

  const auto victim_it = std::min_element(set.begin(), set.end(), [](const TlbEntry& a, const TlbEntry& b) {
    return a.last_used < b.last_used;
  });

  if (victim_it != set.end()) {
    ++tick_;
    victim_it->pid = pid;
    victim_it->vpn = vpn;
    victim_it->pfn = pfn;
    victim_it->perms = perms;
    victim_it->valid = true;
    victim_it->last_used = tick_;
  }
}

void Tlb::invalidate(Pid pid, Vpn vpn) {
  if (!enable_) {
    return;
  }

  const auto index = set_index(vpn);
  auto& set = sets_.at(index);
  for (auto& entry : set) {
    if (!entry.valid) {
      continue;
    }
    if (entry.vpn != vpn) {
      continue;
    }
    if (asid_ && entry.pid != pid) {
      continue;
    }
    entry.valid = false;
  }
}

// If ASID is off: flush everything
// If ASID is on: flush only entries belonging to that pid
void Tlb::flush(Pid pid) {
  if (!enable_) {
    return;
  }
  for (auto& set : sets_) {
    for (auto& entry : set) {
      if (!entry.valid) {
        continue;
      }
      if (asid_ && entry.pid != pid) {
        continue;
      }
      entry.valid = false;
    }
  }
}

bool Tlb::enabled() const {
  return enable_;
}

std::size_t Tlb::set_index(Vpn vpn) const {
  if (num_sets_ == 0) {
    return 0;
  }
  return static_cast<std::size_t>(vpn % static_cast<Vpn>(num_sets_));
}

}  // namespace vmsim
