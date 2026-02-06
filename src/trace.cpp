#include "trace.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace vmsim {

TraceReader::TraceReader(std::string path) : path_(std::move(path)) {}

bool TraceReader::ok() const {
  std::ifstream file(path_);
  return file.good();
}

const std::string& TraceReader::path() const {
  return path_;
}

std::vector<TraceEntry> TraceReader::read_all() const {
  std::vector<TraceEntry> entries;
  // open the file
  std::ifstream file(path_);
  if (!file) {
    return entries;
  }

  // reads line by line
  std::string line;
  while (std::getline(file, line)) {
    // skips empty or comment lines starting with #
    if (line.empty()) {
      continue;
    }
    if (!line.empty() && line.front() == '#') {
      continue;
    }

    std::istringstream iss(line);
    std::string first;
    std::string second;
    std::string third;

    if (!(iss >> first >> second)) {
      continue;
    }

    TraceEntry entry{};

    const bool first_is_number =
        !first.empty() && std::all_of(first.begin(), first.end(), [](unsigned char c) { return std::isdigit(c); });

    if (second.size() == 1U && first_is_number) {
      // Format: PID OP ADDR
      entry.pid = static_cast<Pid>(std::stoul(first, nullptr, 0));
      const char op_char = second.front();
      if (!parse_op(op_char, entry.op)) {
        continue;
      }
      if (!(iss >> third)) {
        continue;
      }
      entry.vaddr = static_cast<Vaddr>(std::stoul(third, nullptr, 0));
    } else {
      // Format: OP ADDR
      const char op_char = first.front();
      if (!parse_op(op_char, entry.op)) {
        continue;
      }
      entry.vaddr = static_cast<Vaddr>(std::stoul(second, nullptr, 0));
    }

    entries.push_back(entry);
  }

  return entries;
}

// example trace
std::vector<TraceEntry> TraceReader::sample_trace() {
  return {
      {0, Op::Read, 0x00001000},
      {0, Op::Write, 0x00001004},
      {0, Op::Read, 0x00002000},
      {0, Op::Execute, 0x00003000},
      {0, Op::Write, 0x00004000},
      {0, Op::Read, 0x00001008},
  };
}

}  // namespace vmsim
