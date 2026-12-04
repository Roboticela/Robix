# Toolchain conformance

Run `python -B Bootstrap/Build.py conformance --List` to see the development test groups. Use one or more `--Suite` options to select groups, or omit them to run every group. The runner checks the bootstrap artifacts, grammar registry, test inventory, and LLVM prerequisites before running the selection. Shared cases run once.

Toolchain-wide tests live here. Seed-only conformance lives in `Bootstrap/Tests`. Built-in package tests stay with their package manifests under `Packages/Builtin` and use `.test.rx`. Workload measurements belong under `Benchmarks`.

Keep expected-invalid source in `Tests/Fixtures/Invalid` with the `.rx.txt` suffix. The runner copies fixtures into a temporary workspace as `.rx` and asserts diagnostic codes from both tools. Each suite gets its own temporary output area, removed when the run exits.
