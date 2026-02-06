# vmsim

A C++ virtual memory system emulator that replays memory-access traces through a simulated VM subsystem. It models a multi-level page table, a configurable TLB, page faults, eviction policies, optional swap-backed paging, and a cycle-based cost model.

## Features

- Configurable page size and page-table layout
- Set-associative TLB with optional ASID tagging
- FIFO/Clock/LRU/Aging replacement policies
- Optional swap simulation with disk I/O costs
- Cycle-based cost model and AMAT
- JSON stats output

## High-Level Architecture

Pipeline for each access:
1. Parse `(pid, op, vaddr)` where `op ∈ {R,W,X}`.
2. Compute `vpn` and `offset` from `vaddr`.
3. If TLB is enabled, lookup `(pid, vpn)`.
4. On TLB hit: check permissions, update metadata, return physical address.
5. On TLB miss (or TLB disabled): walk the page table.
6. If PTE invalid: page fault, allocate or evict a frame, update PTE (and swap-in if needed).
7. Insert mapping into the TLB (if enabled) and return the physical address.

Major modules:
- `TraceReader` parses trace files.
- `VMSystem` orchestrates the access path.
- `PageTable` implements a 2-level 32-bit page table.
- `Tlb` simulates a set-associative TLB with LRU replacement.
- `FrameAllocator` + replacement policy (FIFO/Clock/LRU/Aging).
- `SwapManager` tracks swap slots and I/O cost.

## Addressing Model

### Virtual Address

- 32-bit `Vaddr` (`uint32_t`).
- Page size is configurable (default 4KB).
- Offset bits = `log2(page_size)` (default 12).
- VPN = `vaddr >> offset_bits`.

### Page Table Layout (2-level)

Configurable via `--l1-bits` and `--l2-bits`. Default: `l1_bits=10`, `l2_bits=10`.

Example (4KB pages, 32-bit VA):

```
| 31 ... 22 | 21 ... 12 | 11 ... 0 |
|   L1 idx  |   L2 idx  |  offset  |
```

- `L1 index = (vpn >> l2_bits) & ((1 << l1_bits) - 1)`
- `L2 index = vpn & ((1 << l2_bits) - 1)`
- L1 contains pointers to L2 tables (allocated on demand).

### Physical Address

Physical address is computed as:

```
paddr = pfn * page_size + offset
```

## Page Table Entry (PTE)

Fields (see `include/page_table.h`):
- `valid`: mapping exists in RAM
- `pfn`: physical frame number
- `dirty`: written to since last load
- `referenced`: used by replacement policies
- `swapped`: evicted to swap
- `swap_slot`: slot index for swap
- `perms`: read/write/execute (all enabled by default)

## TLB Design

Configurable set-associative TLB:
- `--tlb-entries`: total entries
- `--tlb-assoc`: associativity (1 = direct-mapped, entries = fully associative)
- `--tlb <on|off>`: enable/disable
- `--tlb-asid <on|off>`: tag by PID (ASID). If off, the TLB flushes on PID change.

Indexing:
- `num_sets = entries / assoc`
- `set_index = vpn % num_sets`

Each entry stores:
- `(pid, vpn, pfn)`
- `perms`
- `valid`
- `last_used` timestamp (for LRU)

## Page Fault Handling

On a TLB miss, the page table is walked.

If PTE invalid:
1. Page fault recorded.
2. Allocate a free frame if available.
3. Otherwise, evict a victim via replacement policy.
4. If the page was swapped, read it back and clear `swapped`.
5. Update PTE → valid, set PFN, mark referenced, mark dirty if `W`.

On permission failure, the access is rejected.

## Frame Allocation + Eviction

Physical memory is modeled as an array of frames:
- `FrameInfo`: `(used, pid, vpn, dirty, referenced)`

Policy interface:
- `on_access(pfn)`
- `on_map(pfn)`
- `on_unmap(pfn)`
- `pick_victim()`

Implemented policies:
- FIFO: queue of mapped frames
- Clock: circular pointer + referenced bit
- LRU: timestamp-based
- Aging: 8-bit aging counters with periodic decay

Eviction does:
- Increment eviction stats
- If dirty -> writeback cost
- If swap enabled -> write to swap slot and mark PTE swapped
- Invalidate PTE and TLB entry

## Swap Manager

Swap is a metadata-backed simulation:
- Evictions of dirty pages can write to a swap slot.
- Page faults on `swapped` pages trigger a swap-in.

Metrics tracked:
- `swap_ins`, `swap_outs`
- Disk read/write cycle costs

## Cost Model + AMAT

Costs are configurable (see `configs/costs.json`):
- `tlb_hit`
- `page_walk` (per level)
- `page_fault`
- `disk_read`
- `disk_write`

The simulator accumulates:
- Total cycles
- Cycles by category
- AMAT = `cycles / accesses`

## Stats Output

Printed summary includes:
- Accesses
- TLB hits/misses + rate
- Page faults + rate
- Evictions, writebacks, swap ins/outs
- Page walks
- Cycles + breakdown
- AMAT

JSON output via `--stats-out results.json` includes:
- Stats + rates
- Cycle breakdown
- Configuration snapshot

## Build

From the repo root:

```sh
cmake -B build
cmake --build build -j
```

## Run

Run from the repo root.

Minimum CLI example (defaults for all other settings):
```sh
./build/vmsim
```

Uses the traces/process_benchmark.trace file
```sh
./build/vmsim --trace traces/process_benchmark.trace
```

### Usage

```sh
Usage: ./build/vmsim [options]
  --trace <path>         Path to trace file
  --frames <n>           Number of physical frames
  --page-size <n>        Page size in bytes (power of two)
  --l1-bits <n>          L1 page table bits
  --l2-bits <n>          L2 page table bits
  --tlb-entries <n>      TLB entries
  --tlb-assoc <n>        TLB associativity
  --tlb <on|off>         Enable/disable TLB simulation
  --tlb-asid <on|off>    Enable ASID tagging in TLB
  --policy <fifo|clock|lru|aging>  Replacement policy
  --swap <on|off>        Enable swap simulation
  --costs <path>         Load cost model JSON
  --stats-out <path>     Output stats JSON
  --help                 Show this message
```

### Parameter Examples

```sh
# Larger page size and more frames
./build/vmsim --trace traces/process_benchmark.trace --frames 512 --page-size 8192 --policy lru

# Disable TLB and use FIFO replacement
./build/vmsim --trace traces/process_benchmark.trace --tlb off --policy fifo

# Change TLB configuration
./build/vmsim --trace traces/process_benchmark.trace --tlb-entries 128 --tlb-assoc 4 --policy clock

# Emit JSON stats
./build/vmsim --trace traces/process_benchmark.trace --policy lru --stats-out results.json

# Use a custom cost model
./build/vmsim --trace traces/process_benchmark.trace --policy aging --costs configs/costs.json
```

### Scripted Runs

Run the sweep script (emits CSVs under `results/phase_runs/`):

```sh
./scripts/run_phase_runs.sh
```

## Cost Model JSON

```json
{
  "tlb_hit": 1,
  "page_walk": 20,
  "page_fault": 10000,
  "disk_read": 100000,
  "disk_write": 100000
}
```

Pass with `--costs configs/costs.json` or your own file.

## Trace Format

Each line is either `op addr` or `pid op addr`, where `op ∈ {R,W,X}` and `addr` is hex.

```
R 0x0040A123
W 0x7FFEE010
X 0x00401000
```

Optional PID prefix:

```
1 R 0x0040A123
2 W 0x7FFEE010
```


## Example Results

These tables are illustrative and were generated from a specific run. Regenerate using `./scripts/run_phase_runs.sh` for current results.

<details>
<summary>Show example results</summary>

### Frames
Given: accesses=100000, page_size=4096, tlb_entries=64, tlb_assoc=4, tlb_enabled=on, tlb_asid=on, policy=lru, swap=off
|   frames |   tlb_hit_rate |   page_fault_rate |      cycles |    amat |
|---------:|---------------:|------------------:|------------:|--------:|
|       64 |        0.08552 |           0.89474 | 2.04895e+09 | 40979   |
|      128 |        0.10364 |           0.78932 | 1.9227e+09  | 38454.1 |
|      256 |        0.10464 |           0.59358 | 1.62493e+09 | 32498.6 |
|      512 |        0.10464 |           0.25588 | 8.76081e+08 | 17521.6 |

---


### Page Size
Given: accesses=100000, frames=256, tlb_entries=64, tlb_assoc=4, tlb_enabled=on, tlb_asid=on, policy=lru, swap=off
|   page_size |   tlb_hit_rate |   page_fault_rate |      cycles |     amat |
|------------:|---------------:|------------------:|------------:|---------:|
|        4096 |        0.10464 |           0.59358 | 1.62493e+09 | 32498.6  |
|        8192 |        0.17902 |           0.34688 | 1.12153e+09 | 22430.6  |
|       16384 |        0.2814  |           0.05002 | 1.93297e+08 |  3865.94 |

---


### Policy
Given: accesses=100000, frames=256, page_size=4096, tlb_entries=64, tlb_assoc=4, tlb_enabled=on, tlb_asid=on, swap=off
| policy   |   tlb_hit_rate |   page_fault_rate |     cycles |    amat |
|:---------|---------------:|------------------:|-----------:|--------:|
| fifo     |        0.10204 |           0.60886 | 1698775920 | 33975.5 |
| clock    |        0.10462 |           0.59978 | 1657130760 | 33142.6 |
| lru      |        0.10464 |           0.59358 | 1624930720 | 32498.6 |
| aging    |        0.09734 |           0.5974  | 1294155320 | 25883.1 |

---


### TLB Enabled
Given: accesses=100000, frames=256, page_size=4096, tlb_entries=64, tlb_assoc=4, tlb_asid=on, policy=lru, swap=off
| tlb_enabled   |   tlb_hit_rate |   page_fault_rate |     cycles |    amat |
|:--------------|---------------:|------------------:|-----------:|--------:|
| True          |        0.10464 |           0.59358 | 1624930720 | 32498.6 |
| False         |        0       |           0.59358 | 1625090000 | 32501.8 |

---


### TLB Entries
Given: accesses=100000, frames=256, page_size=4096, tlb_assoc=4, tlb_enabled=on, tlb_asid=on, policy=lru, swap=off
|   tlb_entries |   tlb_hit_rate |   page_fault_rate |      cycles |    amat |
|--------------:|---------------:|------------------:|------------:|--------:|
|            16 |        0.02652 |           0.59358 | 1.62509e+09 | 32501.7 |
|            32 |        0.05284 |           0.59358 | 1.62503e+09 | 32500.7 |
|            64 |        0.10464 |           0.59358 | 1.62493e+09 | 32498.6 |
|           128 |        0.20498 |           0.59358 | 1.62473e+09 | 32494.6 |

---


### TLB Assoc
Given: accesses=100000, frames=256, page_size=4096, tlb_entries=64, tlb_enabled=on, tlb_asid=on, policy=lru, swap=off
|   tlb_assoc |   tlb_hit_rate |   page_fault_rate |      cycles |    amat |
|------------:|---------------:|------------------:|------------:|--------:|
|           1 |        0.10368 |           0.59358 | 1.62493e+09 | 32498.7 |
|           2 |        0.10464 |           0.59358 | 1.62493e+09 | 32498.6 |
|           4 |        0.10464 |           0.59358 | 1.62493e+09 | 32498.6 |

---

### ASID
Given: accesses=100000, frames=256, page_size=4096, tlb_entries=64, tlb_assoc=4, tlb_enabled=on, policy=lru, swap=off
| tlb_asid   |   tlb_hit_rate |   page_fault_rate |     cycles |    amat |
|:-----------|---------------:|------------------:|-----------:|--------:|
| True       |        0.10464 |           0.59358 | 1624930720 | 32498.6 |
| False      |        0.00174 |           0.59358 | 1625136520 | 32502.7 |

---


### Swap
Given: accesses=100000, frames=256, page_size=4096, tlb_entries=64, tlb_assoc=4, tlb_enabled=on, tlb_asid=on, policy=lru
| swap   |   tlb_hit_rate |   page_fault_rate |   swap_ins |   swap_outs |     cycles |   amat |
|:-------|---------------:|------------------:|-----------:|------------:|-----------:|-------:|
| True   |        0.08552 |           0.89474 |      15743 |       15997 | 3623248960 |  72465 |
| False  |        0.08552 |           0.89474 |          0 |           0 | 2048948960 |  40979 |

---

</details>
