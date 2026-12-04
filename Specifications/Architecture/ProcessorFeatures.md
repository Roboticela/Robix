# Processor features and compatibility

Generic selects the LLVM baseline for the target. On x86-64, the baseline includes scalar floating point and SSE2. On AArch64, the Robix baseline uses A64, floating point, and AdvSIMD. Native CPU selection uses LLVM's detected host CPU and is limited to matching native builds. Explicit CPU names are selected from the target registry. [LLVM target attributes](https://releases.llvm.org/18.1.8/docs/LangRef.html#function-attributes)

Use `--Features="+AVX2,-AVX512F"` with Generic to enable or disable optional features. The equals form also accepts a selection that starts with a minus sign. AArch64 supports selections such as `+SVE,-CRC` through the LLVM target-machine path. Robix validates feature names, prerequisites, and mandatory floating-point support. Mismatches produce Target004. Managed LTO and PGO support the portable and Native selections.

`platforms --Target <target> --Cpu <cpu> --Features <selection>` reports compile-time selection. `--DetectHardware` separately queries the host. In a project manifest, ProcessorFeatures sets the compile-time selection and ForProcessorFeature restricts an artifact to builds with the required feature enabled. Use separate artifact entries for generic and accelerated implementations.

Record a packaged native dependency's feature contract with RequireFeature inside its NativeArtifact block. Managed compilation checks that contract before linking. Use `compile --ProcessorReport <path.json>` to record an output's CPU, required features, target, and digest.

`processor-dispatch <baseline> <optimized> <report>` selects between reviewed executables at runtime. The optimized executable must match the report and use Generic with explicit features. The baseline is supplied by the caller and must be portable. Arguments after the report path are passed to the selected executable.
