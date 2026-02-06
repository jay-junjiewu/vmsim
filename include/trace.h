#pragma once

#include <string>
#include <vector>

#include "common.h"

namespace vmsim {

struct TraceEntry {
  Pid pid = 0;
  Op op = Op::Read;
  Vaddr vaddr = 0;
};

// trace input reader. trace is a list of memory accesses 
// who accessed what address, and whether it was a read/write/execute
class TraceReader {
 public:
  // constuctor
  explicit TraceReader(std::string path);

  bool ok() const; // checks whether file can be opened
  const std::string& path() const;

  // parses the file into a vector of TraceEntry
  std::vector<TraceEntry> read_all() const;
  static std::vector<TraceEntry> sample_trace();

 private:
  std::string path_; // file path
};

}  // namespace vmsim
