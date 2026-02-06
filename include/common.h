#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace vmsim {

using Pid = std::uint32_t;
using Vaddr = std::uint32_t;
using Vpn = std::uint32_t;
using Pfn = std::uint32_t;
using Tick = std::uint64_t; // logical timestamp for page replacement

enum class Op : std::uint8_t {
  Read,
  Write,
  Execute,
};

struct Perms {
  bool read = true;
  bool write = true;
  bool execute = true;
};

inline std::string to_string(Op op) {
  switch (op) {
    case Op::Read:
      return "R";
    case Op::Write:
      return "W";
    case Op::Execute:
      return "X";
  }
  return "?";
}

inline bool parse_op(char c, Op& out) {
  switch (c) {
    case 'R':
      out = Op::Read;
      return true;
    case 'W':
      out = Op::Write;
      return true;
    case 'X':
      out = Op::Execute;
      return true;
    default:
      return false;
  }
}

inline bool allows(const Perms& perms, Op op) {
  switch (op) {
    case Op::Read:
      return perms.read;
    case Op::Write:
      return perms.write;
    case Op::Execute:
      return perms.execute;
  }
  return false;
}

}  // namespace vmsim
