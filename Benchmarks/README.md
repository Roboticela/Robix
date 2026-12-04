# Benchmarks

Keep matched implementations under `C` and `Robix`. Run `python -B Bootstrap/Build.py benchmark --List` to see available and reserved workloads, including the explicitly low-level variants. The default comparison uses the paired scalar C and Robix implementations. Use `--Workload FunctionCalls` from the checkout to compare the separate helper-call workload.

Each run builds in an isolated temporary directory and writes measurements as JSON to stdout. Save reports under `Build/Benchmarks` or another generated-output location. Reports identify the target, C and Robix toolchains, seed digest, compiler flags, input size, and checksum. The comparison harness checks equivalent results before reporting timings.

Run development conformance through the separate `conformance` command.
