#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "common.h"
#include "replacement.h"

namespace vmsim {

// metadata for one physical frame
struct FrameInfo {
  bool used = false; // frame currently allocated to some page?
  Pid pid = 0; // process owns the page
  Vpn vpn = 0; // virtual page number
  bool dirty = false; // was the page written to?
  bool referenced = false; // was it accessed recently?
};

// physical memory (frame) manager
class FrameAllocator {
 public:
  // constructor 
  FrameAllocator(std::size_t num_frames, ReplacementPolicy& policy);

  // find an unused frame
  std::optional<Pfn> alloc_free_frame();
  // choose a frame to evict
  Pfn pick_victim();

  // mark a PFN as holding a specific page
  void map_frame(Pfn pfn, Pid pid, Vpn vpn, bool dirty);
  // free a PFN
  void unmap_frame(Pfn pfn);

  // tell policy that a frame was used
  void on_access(Pfn pfn);

  // safe frame access
  FrameInfo& info(Pfn pfn);
  const FrameInfo& info(Pfn pfn) const;

  // number of frames in RAM
  std::size_t size() const;
  // checks if any frame is unused
  bool has_free() const;

 private:
  std::vector<FrameInfo> frames_;
  ReplacementPolicy& policy_;
};

}  // namespace vmsim
