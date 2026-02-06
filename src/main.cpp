#include <cctype>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "config.h"
#include "trace.h"
#include "vm_system.h"

namespace vmsim {
namespace {

struct RunConfig {
  std::string trace_path = "traces/sample.trace";
  std::string stats_out;
  std::string costs_path;
  VmConfig vm{};
};

void print_usage(const char* argv0) {
  std::cout << "Usage: " << argv0 << " [options]\n";
  std::cout << "  --trace <path>         Path to trace file\n";
  std::cout << "  --frames <n>           Number of physical frames\n";
  std::cout << "  --page-size <n>        Page size in bytes (power of two)\n";
  std::cout << "  --l1-bits <n>          L1 page table bits\n";
  std::cout << "  --l2-bits <n>          L2 page table bits\n";
  std::cout << "  --tlb-entries <n>      TLB entries\n";
  std::cout << "  --tlb-assoc <n>        TLB associativity\n";
  std::cout << "  --tlb <on|off>         Enable/disable TLB simulation\n";
  std::cout << "  --tlb-asid <on|off>    Enable ASID tagging in TLB\n";
  std::cout << "  --policy <fifo|clock|lru|aging>  Replacement policy\n";
  std::cout << "  --swap <on|off>        Enable swap simulation\n";
  std::cout << "  --costs <path>         Load cost model JSON\n";
  std::cout << "  --stats-out <path>     Output stats JSON\n";
  std::cout << "  --help                 Show this message\n";
}

// attempt at converting a string into a std::size_t
std::optional<std::size_t> parse_size(const std::string& value) {
  try {
    return static_cast<std::size_t>(std::stoull(value, nullptr, 0));
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

// attempt at converting a string into a bool
std::optional<bool> parse_bool(const std::string& value) {
  if (value == "on" || value == "true" || value == "1") {
    return true;
  }
  if (value == "off" || value == "false" || value == "0") {
    return false;
  }
  return std::nullopt;
}

// Finds "key": <number> in json and returns the number as uint64_t
std::optional<std::uint64_t> find_json_number(const std::string& text, const std::string& key) {
  // finds the key in json ("key")
  const std::string quoted = "\"" + key + "\"";
  const auto key_pos = text.find(quoted);
  if (key_pos == std::string::npos) {
    return std::nullopt;
  }

  // find the colon after the key ("key" : value)
  auto colon_pos = text.find(':', key_pos + quoted.size());
  if (colon_pos == std::string::npos) {
    return std::nullopt;
  }

  // skip whitespace after the colon
  ++colon_pos;
  while (colon_pos < text.size() && std::isspace(static_cast<unsigned char>(text[colon_pos]))) {
    ++colon_pos;
  }

  // scan the numeric token, hex also accepted
  auto end = colon_pos;
  while (end < text.size()) {
    const unsigned char c = static_cast<unsigned char>(text[end]);
    if (std::isdigit(c) == 0 && c != 'x' && c != 'X' && c != 'a' && c != 'b' && c != 'c' && c != 'd' &&
        c != 'e' && c != 'f' && c != 'A' && c != 'B' && c != 'C' && c != 'D' && c != 'E' && c != 'F') {
      break;
    }
    ++end;
  }

  // reject empty values
  if (end == colon_pos) {
    return std::nullopt;
  }

  // convert to an integer
  try {
    return static_cast<std::uint64_t>(std::stoull(text.substr(colon_pos, end - colon_pos), nullptr, 0));
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

// loads a json file and fills in fields of CostModel if they exist.
bool load_costs_json(const std::string& path, CostModel& costs) {
  std::ifstream file(path);
  if (!file) {
    return false;
  }

  // read entire file into a string
  std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  bool any = false;

  if (auto value = find_json_number(content, "tlb_hit")) {
    costs.tlb_hit = value.value();
    any = true;
  }
  if (auto value = find_json_number(content, "page_walk")) {
    costs.page_walk = value.value();
    any = true;
  }
  if (auto value = find_json_number(content, "page_fault")) {
    costs.page_fault = value.value();
    any = true;
  }
  if (auto value = find_json_number(content, "disk_read")) {
    costs.disk_read = value.value();
    any = true;
  }
  if (auto value = find_json_number(content, "disk_write")) {
    costs.disk_write = value.value();
    any = true;
  }

  return any;
}

// write output stats into a file
bool write_stats_json(const std::string& path, const Stats& stats, const VmConfig& config,
                      const std::string& trace_path) {
  std::ofstream out(path);
  if (!out) {
    return false;
  }

  out << "{\n";
  out << "  \"trace\": \"" << trace_path << "\",\n";
  out << "  \"accesses\": " << stats.accesses << ",\n";
  out << "  \"tlb_hits\": " << stats.tlb_hits << ",\n";
  out << "  \"tlb_misses\": " << stats.tlb_misses << ",\n";
  out << "  \"tlb_hit_rate\": " << stats.tlb_hit_rate() << ",\n";
  out << "  \"page_faults\": " << stats.page_faults << ",\n";
  out << "  \"page_fault_rate\": " << stats.page_fault_rate() << ",\n";
  out << "  \"evictions\": " << stats.evictions << ",\n";
  out << "  \"writebacks\": " << stats.writebacks << ",\n";
  out << "  \"swap_ins\": " << stats.swap_ins << ",\n";
  out << "  \"swap_outs\": " << stats.swap_outs << ",\n";
  out << "  \"page_walks\": " << stats.page_walks << ",\n";
  out << "  \"cycles\": " << stats.cycles << ",\n";
  out << "  \"amat\": " << stats.amat() << ",\n";
  out << "  \"cycles_breakdown\": {\n";
  out << "    \"tlb\": " << stats.cycles_tlb << ",\n";
  out << "    \"walk\": " << stats.cycles_walk << ",\n";
  out << "    \"fault\": " << stats.cycles_fault << ",\n";
  out << "    \"disk_read\": " << stats.cycles_disk_read << ",\n";
  out << "    \"disk_write\": " << stats.cycles_disk_write << "\n";
  out << "  },\n";
  out << "  \"config\": {\n";
  out << "    \"frames\": " << config.frames << ",\n";
  out << "    \"page_size\": " << config.pt.page_size << ",\n";
  out << "    \"l1_bits\": " << config.pt.l1_bits << ",\n";
  out << "    \"l2_bits\": " << config.pt.l2_bits << ",\n";
  out << "    \"tlb_entries\": " << config.tlb.entries << ",\n";
  out << "    \"tlb_assoc\": " << config.tlb.assoc << ",\n";
  out << "    \"tlb_enabled\": " << (config.tlb.enable ? "true" : "false") << ",\n";
  out << "    \"tlb_asid\": " << (config.tlb.asid ? "true" : "false") << ",\n";
  out << "    \"policy\": \"" << config.policy << "\",\n";
  out << "    \"swap\": " << (config.swap ? "true" : "false") << "\n";
  out << "  }\n";
  out << "}\n";
  return true;
}

// parses command-line arguments into a config
bool parse_args(int argc, char** argv, RunConfig& out) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--help") {
      print_usage(argv[0]);
      return false;
    }
    if (arg == "--trace" && i + 1 < argc) {
      out.trace_path = argv[++i];
      continue;
    }
    if (arg == "--frames" && i + 1 < argc) {
      const auto value = parse_size(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.frames = value.value();
      continue;
    }
    if (arg == "--page-size" && i + 1 < argc) {
      const auto value = parse_size(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.pt.page_size = value.value();
      continue;
    }
    if (arg == "--l1-bits" && i + 1 < argc) {
      const auto value = parse_size(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.pt.l1_bits = value.value();
      continue;
    }
    if (arg == "--l2-bits" && i + 1 < argc) {
      const auto value = parse_size(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.pt.l2_bits = value.value();
      continue;
    }
    if (arg == "--tlb-entries" && i + 1 < argc) {
      const auto value = parse_size(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.tlb.entries = value.value();
      continue;
    }
    if (arg == "--tlb-assoc" && i + 1 < argc) {
      const auto value = parse_size(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.tlb.assoc = value.value();
      continue;
    }
    if (arg == "--tlb" && i + 1 < argc) {
      const auto value = parse_bool(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.tlb.enable = value.value();
      continue;
    }
    if (arg == "--tlb-asid" && i + 1 < argc) {
      const auto value = parse_bool(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.tlb.asid = value.value();
      continue;
    }
    if (arg == "--policy" && i + 1 < argc) {
      out.vm.policy = argv[++i];
      continue;
    }
    if (arg == "--swap" && i + 1 < argc) {
      const auto value = parse_bool(argv[++i]);
      if (!value) {
        return false;
      }
      out.vm.swap = value.value();
      continue;
    }
    if (arg == "--costs" && i + 1 < argc) {
      out.costs_path = argv[++i];
      continue;
    }
    if (arg == "--stats-out" && i + 1 < argc) {
      out.stats_out = argv[++i];
      continue;
    }

    std::cerr << "Unknown or incomplete argument: " << arg << '\n';
    return false;
  }
  return true;
}

}  // namespace
}  // namespace vmsim

int main(int argc, char** argv) {
  using namespace vmsim;

  // parses command-line arguments into a config
  RunConfig run{};
  if (!parse_args(argc, argv, run)) {
    if (argc > 1) {
      return 1;
    }
  }

  // optionally loads a json cost model
  if (!run.costs_path.empty()) {
    if (!load_costs_json(run.costs_path, run.vm.costs)) {
      std::cerr << "Failed to load costs JSON: " << run.costs_path << '\n';
      return 1;
    }
  }

  // reads a memory-access trace (or uses a built-in sample)
  TraceReader reader(run.trace_path);
  auto trace = reader.read_all();

  if (trace.empty()) {
    std::cout << "Trace file not found or empty: " << reader.path() << '\n';
    std::cout << "Using sample in-memory trace instead." << '\n';
    trace = TraceReader::sample_trace();
  }

  // runs the simulation by replaying the trace into VMSystem
  try {
    VMSystem vm(run.vm);

    for (const auto& entry : trace) {
      vm.access(entry.pid, entry.op, entry.vaddr);
    }

    // prints a summary
    std::cout << "Trace entries: " << trace.size() << '\n';
    std::cout << vm.stats().summary();

    // optionally writes stats to JSON
    if (!run.stats_out.empty()) {
      if (!write_stats_json(run.stats_out, vm.stats(), run.vm, reader.path())) {
        std::cerr << "Failed to write stats JSON: " << run.stats_out << '\n';
        return 1;
      }
      std::cout << "Stats written to: " << run.stats_out << '\n';
    }
  } catch (const std::exception& ex) {
    std::cerr << "Error: " << ex.what() << '\n';
    return 1;
  }

  return 0;
}
