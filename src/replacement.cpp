#include "replacement.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace vmsim {

std::unique_ptr<ReplacementPolicy> make_replacement_policy(const std::string& name,
                                                           std::size_t num_frames) {
  std::string lowered = name;
  std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });

  if (lowered == "fifo") {
    return std::make_unique<FifoReplacement>(num_frames);
  }
  if (lowered == "clock") {
    return std::make_unique<ClockReplacement>(num_frames);
  }
  if (lowered == "lru") {
    return std::make_unique<LruReplacement>(num_frames);
  }
  if (lowered == "aging") {
    return std::make_unique<AgingReplacement>(num_frames);
  }

  throw std::invalid_argument("Unknown replacement policy: " + name);
}

}  // namespace vmsim
