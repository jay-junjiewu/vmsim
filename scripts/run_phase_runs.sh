#!/usr/bin/env bash
set -euo pipefail

TRACE=${TRACE:-traces/process_benchmark.trace}
OUT_DIR=${OUT_DIR:-results/phase_runs}
VMSIM=./build/vmsim

# Global defaults
DEFAULT_FRAMES=256
DEFAULT_PAGE_SIZE=4096
DEFAULT_TLB_ENTRIES=64
DEFAULT_TLB_ASSOC=4
DEFAULT_TLB_ENABLED=on
DEFAULT_TLB_ASID=on
DEFAULT_POLICY=lru
DEFAULT_SWAP=off

# Value sets
FRAMES=(64 128 256 512)
PAGE_SIZES=(4096 8192 16384)
TLB_ENTRIES=(16 32 64 128)
TLB_ASSOCS=(1 2 4)
POLICIES=(fifo clock lru aging)
SWAP=(on off)
TLB_ENABLE=(on off)
TLB_ASID=(on off)

mkdir -p "$OUT_DIR"

ALL_COLS=(
  trace frames page_size tlb_entries tlb_assoc tlb_enabled tlb_asid policy swap
  accesses tlb_hits tlb_misses tlb_hit_rate page_faults page_fault_rate evictions
  writebacks swap_ins swap_outs page_walks cycles amat cycles_tlb cycles_walk
  cycles_fault cycles_disk_read cycles_disk_write
)
PHASE0_COLS=(frames tlb_hit_rate page_fault_rate cycles amat)
PHASE2_COLS=(page_size tlb_hit_rate page_fault_rate cycles amat)
PHASE3_COLS=(policy tlb_hit_rate page_fault_rate cycles amat)
PHASE4_COLS=(tlb_enabled tlb_hit_rate page_fault_rate cycles amat)
PHASE5_COLS=(tlb_entries tlb_hit_rate page_fault_rate cycles amat)
PHASE6_COLS=(tlb_assoc tlb_hit_rate page_fault_rate cycles amat)
PHASE7_COLS=(tlb_asid tlb_hit_rate page_fault_rate cycles amat)
PHASE8_COLS=(swap tlb_hit_rate page_fault_rate swap_ins swap_outs cycles amat)

get_cols() {
  local name="$1"
  local decl
  decl=$(declare -p "$name" 2>/dev/null || true)
  if [[ "$decl" == declare\ -a* ]]; then
    eval "COLS=(\"\${${name}[@]}\")"
  else
    local value
    value="$(eval "printf '%s' \"\${$name-}\"")"
    IFS=' ' read -r -a COLS <<< "$value"
  fi
}

write_header() {
  local out="$1"
  shift
  local cols=("$@")
  (IFS=,; echo "${cols[*]}") > "$out"
}

append_row_from_json() {
  local json="$1"
  shift
  local cols=("$@")
  python3 - <<'PY' "$json" "${cols[@]}"
import json,sys
path=sys.argv[1]
cols=sys.argv[2:]
with open(path) as f:
    d=json.load(f)
cb=d["cycles_breakdown"]
cfg=d["config"]
values={
    "trace": d.get("trace",""),
    "frames": cfg.get("frames"),
    "page_size": cfg.get("page_size"),
    "tlb_entries": cfg.get("tlb_entries"),
    "tlb_assoc": cfg.get("tlb_assoc"),
    "tlb_enabled": cfg.get("tlb_enabled"),
    "tlb_asid": cfg.get("tlb_asid"),
    "policy": cfg.get("policy"),
    "swap": cfg.get("swap"),
    "accesses": d.get("accesses"),
    "tlb_hits": d.get("tlb_hits"),
    "tlb_misses": d.get("tlb_misses"),
    "tlb_hit_rate": d.get("tlb_hit_rate"),
    "page_faults": d.get("page_faults"),
    "page_fault_rate": d.get("page_fault_rate"),
    "evictions": d.get("evictions"),
    "writebacks": d.get("writebacks"),
    "swap_ins": d.get("swap_ins"),
    "swap_outs": d.get("swap_outs"),
    "page_walks": d.get("page_walks"),
    "cycles": d.get("cycles"),
    "amat": d.get("amat"),
    "cycles_tlb": cb.get("tlb"),
    "cycles_walk": cb.get("walk"),
    "cycles_fault": cb.get("fault"),
    "cycles_disk_read": cb.get("disk_read"),
    "cycles_disk_write": cb.get("disk_write"),
}
row=[values.get(c,"") for c in cols]
print(",".join(str(x) for x in row))
PY
}

run_one() {
  local trace="$1"
  local frames="$2"
  local page_size="$3"
  local tlb_entries="$4"
  local tlb_assoc="$5"
  local tlb_enabled="$6"
  local tlb_asid="$7"
  local policy="$8"
  local swap="$9"
  shift 9
  local cols=("$@")

  local tmp
  tmp="$(mktemp)"
  "$VMSIM" --trace "$trace" \
    --frames "$frames" \
    --page-size "$page_size" \
    --tlb-entries "$tlb_entries" \
    --tlb-assoc "$tlb_assoc" \
    --tlb "$tlb_enabled" \
    --tlb-asid "$tlb_asid" \
    --policy "$policy" \
    --swap "$swap" \
    --stats-out "$tmp" >/dev/null
  append_row_from_json "$tmp" "${cols[@]}"
  rm -f "$tmp"
}

# Phase 0 (baseline sweep): sweep frames, constants all others
PHASE0="$OUT_DIR/phase_0_baseline_frames.csv"
echo "Phase 0 sweep: frames; constants: page_size=$DEFAULT_PAGE_SIZE, tlb_entries=$DEFAULT_TLB_ENTRIES, tlb_assoc=$DEFAULT_TLB_ASSOC, tlb_enabled=$DEFAULT_TLB_ENABLED, tlb_asid=$DEFAULT_TLB_ASID, policy=$DEFAULT_POLICY, swap=$DEFAULT_SWAP"
get_cols PHASE0_COLS
write_header "$PHASE0" "${COLS[@]}"
for frames in "${FRAMES[@]}"; do
  run_one "$TRACE" "$frames" "$DEFAULT_PAGE_SIZE" "$DEFAULT_TLB_ENTRIES" "$DEFAULT_TLB_ASSOC" \
    "$DEFAULT_TLB_ENABLED" "$DEFAULT_TLB_ASID" "$DEFAULT_POLICY" "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE0"
done

# Phase 2 (page size impact): sweep page_size; constants frames=256, policy=lru, others default
PHASE2="$OUT_DIR/phase_2_page_size.csv"
echo "Phase 2 sweep: page_size; constants: frames=256, policy=lru, tlb_entries=$DEFAULT_TLB_ENTRIES, tlb_assoc=$DEFAULT_TLB_ASSOC, tlb_enabled=$DEFAULT_TLB_ENABLED, tlb_asid=$DEFAULT_TLB_ASID, swap=$DEFAULT_SWAP"
get_cols PHASE2_COLS
write_header "$PHASE2" "${COLS[@]}"
for page_size in "${PAGE_SIZES[@]}"; do
  run_one "$TRACE" 256 "$page_size" "$DEFAULT_TLB_ENTRIES" "$DEFAULT_TLB_ASSOC" \
    "$DEFAULT_TLB_ENABLED" "$DEFAULT_TLB_ASID" lru "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE2"
done

# Phase 3 (policy impact): sweep policy; constants all others
PHASE3="$OUT_DIR/phase_3_policy.csv"
echo "Phase 3 sweep: policy; constants: frames=$DEFAULT_FRAMES, page_size=$DEFAULT_PAGE_SIZE, tlb_entries=$DEFAULT_TLB_ENTRIES, tlb_assoc=$DEFAULT_TLB_ASSOC, tlb_enabled=$DEFAULT_TLB_ENABLED, tlb_asid=$DEFAULT_TLB_ASID, swap=$DEFAULT_SWAP"
get_cols PHASE3_COLS
write_header "$PHASE3" "${COLS[@]}"
for policy in "${POLICIES[@]}"; do
  run_one "$TRACE" "$DEFAULT_FRAMES" "$DEFAULT_PAGE_SIZE" "$DEFAULT_TLB_ENTRIES" "$DEFAULT_TLB_ASSOC" \
    "$DEFAULT_TLB_ENABLED" "$DEFAULT_TLB_ASID" "$policy" "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE3"
done

# Phase 4 (TLB enabled impact): sweep tlb_enabled; constants all others
PHASE4="$OUT_DIR/phase_4_tlb_enabled.csv"
echo "Phase 4 sweep: tlb_enabled; constants: frames=$DEFAULT_FRAMES, page_size=$DEFAULT_PAGE_SIZE, tlb_entries=$DEFAULT_TLB_ENTRIES, tlb_assoc=$DEFAULT_TLB_ASSOC, tlb_asid=$DEFAULT_TLB_ASID, policy=$DEFAULT_POLICY, swap=$DEFAULT_SWAP"
get_cols PHASE4_COLS
write_header "$PHASE4" "${COLS[@]}"
for tlb_enabled in "${TLB_ENABLE[@]}"; do
  run_one "$TRACE" "$DEFAULT_FRAMES" "$DEFAULT_PAGE_SIZE" "$DEFAULT_TLB_ENTRIES" "$DEFAULT_TLB_ASSOC" \
    "$tlb_enabled" "$DEFAULT_TLB_ASID" "$DEFAULT_POLICY" "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE4"
done

# Phase 5 (TLB size impact): sweep tlb_entries; constants tlb_assoc=4, others default
PHASE5="$OUT_DIR/phase_5_tlb_entries.csv"
echo "Phase 5 sweep: tlb_entries; constants: tlb_assoc=4, frames=$DEFAULT_FRAMES, page_size=$DEFAULT_PAGE_SIZE, tlb_enabled=$DEFAULT_TLB_ENABLED, tlb_asid=$DEFAULT_TLB_ASID, policy=$DEFAULT_POLICY, swap=$DEFAULT_SWAP"
get_cols PHASE5_COLS
write_header "$PHASE5" "${COLS[@]}"
for tlb_entries in "${TLB_ENTRIES[@]}"; do
  run_one "$TRACE" "$DEFAULT_FRAMES" "$DEFAULT_PAGE_SIZE" "$tlb_entries" 4 \
    "$DEFAULT_TLB_ENABLED" "$DEFAULT_TLB_ASID" "$DEFAULT_POLICY" "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE5"
done

# Phase 6 (TLB associativity impact): sweep tlb_assoc; constants tlb_entries=64, others default
PHASE6="$OUT_DIR/phase_6_tlb_assoc.csv"
echo "Phase 6 sweep: tlb_assoc; constants: tlb_entries=64, frames=$DEFAULT_FRAMES, page_size=$DEFAULT_PAGE_SIZE, tlb_enabled=$DEFAULT_TLB_ENABLED, tlb_asid=$DEFAULT_TLB_ASID, policy=$DEFAULT_POLICY, swap=$DEFAULT_SWAP"
get_cols PHASE6_COLS
write_header "$PHASE6" "${COLS[@]}"
for tlb_assoc in "${TLB_ASSOCS[@]}"; do
  run_one "$TRACE" "$DEFAULT_FRAMES" "$DEFAULT_PAGE_SIZE" 64 "$tlb_assoc" \
    "$DEFAULT_TLB_ENABLED" "$DEFAULT_TLB_ASID" "$DEFAULT_POLICY" "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE6"
done

# Phase 7 (ASID impact): sweep tlb_asid; constants tlb_enabled=on, others default
PHASE7="$OUT_DIR/phase_7_asid.csv"
echo "Phase 7 sweep: tlb_asid; constants: tlb_enabled=on, frames=$DEFAULT_FRAMES, page_size=$DEFAULT_PAGE_SIZE, tlb_entries=$DEFAULT_TLB_ENTRIES, tlb_assoc=$DEFAULT_TLB_ASSOC, policy=$DEFAULT_POLICY, swap=$DEFAULT_SWAP"
get_cols PHASE7_COLS
write_header "$PHASE7" "${COLS[@]}"
for tlb_asid in "${TLB_ASID[@]}"; do
  run_one "$TRACE" "$DEFAULT_FRAMES" "$DEFAULT_PAGE_SIZE" "$DEFAULT_TLB_ENTRIES" "$DEFAULT_TLB_ASSOC" \
    on "$tlb_asid" "$DEFAULT_POLICY" "$DEFAULT_SWAP" "${COLS[@]}" >> "$PHASE7"
done

# Phase 8 (swap impact under memory pressure): sweep swap; constants frames=64, others default
PHASE8="$OUT_DIR/phase_8_swap_low_mem.csv"
echo "Phase 8 sweep: swap; constants: frames=64, page_size=$DEFAULT_PAGE_SIZE, tlb_entries=$DEFAULT_TLB_ENTRIES, tlb_assoc=$DEFAULT_TLB_ASSOC, tlb_enabled=$DEFAULT_TLB_ENABLED, tlb_asid=$DEFAULT_TLB_ASID, policy=$DEFAULT_POLICY"
get_cols PHASE8_COLS
write_header "$PHASE8" "${COLS[@]}"
for swap in "${SWAP[@]}"; do
  run_one "$TRACE" 64 "$DEFAULT_PAGE_SIZE" "$DEFAULT_TLB_ENTRIES" "$DEFAULT_TLB_ASSOC" \
    "$DEFAULT_TLB_ENABLED" "$DEFAULT_TLB_ASID" "$DEFAULT_POLICY" "$swap" "${COLS[@]}" >> "$PHASE8"
done