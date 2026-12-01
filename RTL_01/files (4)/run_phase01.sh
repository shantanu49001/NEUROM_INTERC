#!/bin/sh
# Phase 0 + Phase 1 tests.  Needs Icarus Verilog (iverilog, vvp).  Run from anywhere.
cd "$(dirname "$0")"
mkdir -p sim
fail=0
run() {   # name, files...
  name=$1; shift
  echo "=============== $name ==============="
  iverilog -g2005 -Wall -I rtl -I tb -o sim/$name.vvp "$@" || { fail=1; return; }
  vvp sim/$name.vvp | tee sim/$name.log
  grep -q "FAIL" sim/$name.log && fail=1
}
run tb_constmem rtl/const_memory.v tb/tb_constmem.v
run tb_simple   rtl/const_memory.v rtl/simple_mesh.v tb/tb_simple.v
[ $fail -eq 0 ] && echo "PHASE 0+1: ALL CLEAN" || echo "PHASE 0+1: PROBLEMS FOUND"
