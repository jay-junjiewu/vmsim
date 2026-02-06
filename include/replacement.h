#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common.h"

namespace vmsim {

struct ReplacementPolicy {
  // called when that frame is accessed (hit in RAM)
  virtual void on_access(Pfn pfn) = 0;
  // called when a frame becomes occupied by a page
  virtual void on_map(Pfn pfn) = 0;
  // called when a frame is evicted
  virtual void on_unmap(Pfn pfn) = 0;
  // choose which frame to evict when RAM is full
  virtual Pfn pick_victim() = 0;
  virtual ~ReplacementPolicy() = default;
};

// evict the oldest-mapped frame
class FifoReplacement final : public ReplacementPolicy {
 public:
  explicit FifoReplacement(std::size_t num_frames);

  void on_access(Pfn pfn) override;
  void on_map(Pfn pfn) override;
  void on_unmap(Pfn pfn) override;
  Pfn pick_victim() override;

 private:
  std::vector<Pfn> queue_;
  std::vector<bool> active_;
};

// like FIFO, but pages get a "second chance" if they were recently referenced
class ClockReplacement final : public ReplacementPolicy {
 public:
  explicit ClockReplacement(std::size_t num_frames);

  void on_access(Pfn pfn) override;
  void on_map(Pfn pfn) override;
  void on_unmap(Pfn pfn) override;
  Pfn pick_victim() override;

 private:
  std::vector<bool> active_;
  std::vector<bool> referenced_;
  std::size_t hand_ = 0;
};

// evict the frame that was used the longest time ago
class LruReplacement final : public ReplacementPolicy {
 public:
  explicit LruReplacement(std::size_t num_frames);

  void on_access(Pfn pfn) override;
  void on_map(Pfn pfn) override;
  void on_unmap(Pfn pfn) override;
  Pfn pick_victim() override;

 private:
  std::vector<bool> active_;
  std::vector<std::uint64_t> last_used_;
  std::uint64_t tick_ = 0;
};

// approximate LRU without storing full timestamps, using an 8-bit age per frame
class AgingReplacement final : public ReplacementPolicy {
 public:
  explicit AgingReplacement(std::size_t num_frames, std::uint32_t interval = 1);

  void on_access(Pfn pfn) override;
  void on_map(Pfn pfn) override;
  void on_unmap(Pfn pfn) override;
  Pfn pick_victim() override;

 private:
  void decay();

  std::vector<bool> active_;
  std::vector<bool> referenced_;
  std::vector<std::uint8_t> counters_;
  std::uint64_t accesses_ = 0;
  std::uint32_t interval_ = 1;
};

// factory, turns string to unique pointer to replacement policy
std::unique_ptr<ReplacementPolicy> make_replacement_policy(const std::string& name,
                                                           std::size_t num_frames);

}  // namespace vmsim
