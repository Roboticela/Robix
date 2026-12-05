param(
    [Parameter(Mandatory)]
    [ValidateSet("x64", "arm64")]
    [string]$Architecture
)

$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true

$policy = Get-Content "$PSScriptRoot/../../Bootstrap/NativeToolchain.json" -Raw | ConvertFrom-Json
$source = Join-Path $env:RUNNER_TEMP "llvm-src"
$build = Join-Path $env:RUNNER_TEMP "llvm-build"
$prefix = Join-Path $env:RUNNER_TEMP "llvm-install"
$triple = @{ x64 = "x86_64-pc-windows-msvc"; arm64 = "aarch64-pc-windows-msvc" }[$Architecture]

git clone --quiet --filter=blob:none --no-checkout --single-branch --depth 1 `
    --config core.longpaths=true --branch "llvmorg-$($policy.LLVMRelease)" `
    https://github.com/llvm/llvm-project.git $source

# Fetch production source for the selected projects and their shared build files.
@(
    "/*", "!/*/", "/cmake/", "/llvm/", "/clang/", "/lld/", "/third-party/",
    "!/llvm/test/", "!/llvm/unittests/", "!/llvm/benchmarks/",
    "!/clang/test/", "!/clang/unittests/", "!/lld/test/",
    "!/llvm/lib/Target/*/", "/llvm/lib/Target/AArch64/", "/llvm/lib/Target/X86/",
    # LLVM's shared target parser generates this table even without the RISC-V backend.
    "/llvm/lib/Target/RISCV/", "!/llvm/lib/Target/RISCV/**/*", "/llvm/lib/Target/RISCV/**/*.td"
) | git -C $source sparse-checkout set --no-cone --stdin
git -C $source checkout --quiet

$components = @(
    "clang", "clang-resource-headers", "lld", "LLVM-C", "llvm-headers",
    "llvm-config", "llvm-ar", "llvm-as", "opt", "llvm-link", "lli", "llc",
    "llvm-objcopy", "llvm-readobj", "llvm-dis", "llvm-nm", "llvm-dwarfdump"
)
if ($Architecture -eq "x64") {
    $components += "llvm-objdump", "llvm-ml"
}

cmake -S (Join-Path $source "llvm") -B $build -G Ninja `
    "-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_INSTALL_PREFIX=$prefix" `
    "-DCMAKE_C_COMPILER=cl" "-DCMAKE_CXX_COMPILER=cl" `
    "-DLLVM_HOST_TRIPLE=$triple" "-DLLVM_ENABLE_PROJECTS=clang;lld" `
    "-DLLVM_TARGETS_TO_BUILD=AArch64;X86" "-DLLVM_BUILD_LLVM_C_DYLIB=ON" `
    "-DLLVM_INCLUDE_TESTS=OFF" "-DLLVM_INCLUDE_BENCHMARKS=OFF" `
    "-DLLVM_INCLUDE_EXAMPLES=OFF" "-DLLVM_INCLUDE_DOCS=OFF" `
    "-DLLVM_ENABLE_ZLIB=OFF" "-DLLVM_ENABLE_ZSTD=OFF" "-DLLVM_ENABLE_LIBXML2=OFF" `
    "-DLLVM_PARALLEL_LINK_JOBS=1" "-DLLVM_DISTRIBUTION_COMPONENTS=$($components -join ';')"

cmake --build $build --target install-distribution
