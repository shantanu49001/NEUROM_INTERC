# ESBMC review patch notes

This patch was prepared from the uploaded `pheromone_event_noc(3).zip`.

## Changes made

1. Replaced `memset()` calls in the formal harnesses and production C files with equivalent C99 aggregate zero-initialization. This targets the unwinding assertion that occurred inside ESBMC's modeled `__memset_impl`.
2. Replaced the production path `memcpy()` in `deposit_handler_create()` with an element-by-element copy after validating the path length.
3. Added `path_len <= MAX_HOPS` checks before the DEPOSIT path is indexed in both:
   - `deposit_handler_on_receive()`
   - the DEPOSIT branch of `route_select_choose()`
4. Converted the old malformed-path expected-failure harness into two positive validity checks:
   - `validity_deposit_path_bound.c`
   - `validity_deposit_route_bound.c`
5. Added both new checks to `run_validity.ps1` and `run_all.ps1`. Removed the obsolete path-overrun expected-failure check from `run_negative_control.ps1`; the cyclic-rank negative control remains.
6. Updated `formal_esbmc/README.md` to describe the new checks and the initialization changes.

## Checks actually performed

- `make all` passed with GCC C99.
- GCC `-fsyntax-only` passed for every validity, induction, BMC, deadlock, and negative-control harness.
- A source scan found no remaining `memset()` or `memcpy()` calls in the project's C files.

## Not claimed

ESBMC was not run in this build environment. These edits are not formal proof results. Please rerun the PowerShell ESBMC suite locally and inspect each verdict. In particular, the Windows CRT warnings (`__security_cookie`, `_HUGE`, `_Inf_C`, etc.) from the previous run have not been independently resolved or solver-checked here.
