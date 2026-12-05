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

# The pinned Clang driver is a separate prebuilt dependency. Windows ARM64 runs
# this x64 driver under OS emulation; both its output and the LLVM build are ARM64.
function Get-ClangPackage($Name, $Sha256, [string[]]$Files) {
    $package = Join-Path $env:RUNNER_TEMP $Name
    $staging = Join-Path $env:RUNNER_TEMP ([IO.Path]::GetFileNameWithoutExtension($Name))
    New-Item -ItemType Directory -Path $staging | Out-Null
    curl.exe --fail --location --retry 3 --silent --show-error --output $package `
        "https://conda.anaconda.org/conda-forge/win-64/$Name"
    if ((Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash -ne $Sha256) {
        throw "SHA-256 mismatch for $Name"
    }
    tar.exe -xf $package -C $staging
    $payload = Get-ChildItem -LiteralPath $staging -Filter "pkg-*.tar.zst"
    tar.exe -xf $payload.FullName -C $clang @Files
}

if ($policy.LLVMRelease -ne "18.1.8") {
    throw "Update the pinned Windows Clang package when changing the LLVM release."
}
$clang = Join-Path $prefix "clang"
New-Item -ItemType Directory -Path $clang -Force | Out-Null
Get-ClangPackage "clang-18-18.1.8-default_hec7ea82_9.conda" `
    "606f1b8cd36c380be8e080fe0571b4495d87929c7ce236c34c31102d10f511a1" `
    @("Library/bin/clang-18.exe", "Library/lib/clang/18/include")
Get-ClangPackage "libzlib-1.3.1-h2466b09_2.conda" `
    "ba945c6493449bed0e6e29883c4943817f7c79cbff52b83360f7b341277c6402" @("Library/bin/zlib.dll")
Get-ClangPackage "zstd-1.5.7-hbeecb71_2.conda" `
    "bc64864377d809b904e877a98d0584f43836c9f2ef27d3d2a1421fa6eae7ca04" @("Library/bin/zstd.dll")
$clangBin = Join-Path $clang "Library/bin"
Move-Item -LiteralPath "$clangBin/clang-18.exe" -Destination "$clangBin/clang.exe"
New-Item -ItemType HardLink -Path "$clangBin/clang++.exe" -Target "$clangBin/clang.exe" | Out-Null
foreach ($driver in @("clang", "clang++")) {
    Set-Content -LiteralPath "$clangBin/$driver.cfg" -Value "--target=$triple" -Encoding ascii
    $installedTarget = & "$clangBin/$driver.exe" -dumpmachine
    if ($installedTarget -notlike "$triple*") {
        throw "$driver targets $installedTarget but the release requires $triple"
    }
}

git clone --quiet --filter=blob:none --no-checkout --single-branch --depth 1 `
    --config core.longpaths=true --branch "llvmorg-$($policy.LLVMRelease)" `
    https://github.com/llvm/llvm-project.git $source

# Fetch production source for the selected projects and their shared build files.
@(
    "/*", "!/*/", "/cmake/", "/llvm/", "/lld/", "/third-party/",
    "!/llvm/test/", "!/llvm/unittests/", "!/llvm/benchmarks/",
    "!/lld/test/",
    "!/llvm/lib/Target/*/", "/llvm/lib/Target/AArch64/", "/llvm/lib/Target/X86/",
    # LLVM's shared target parser generates this table even without the RISC-V backend.
    "/llvm/lib/Target/RISCV/", "!/llvm/lib/Target/RISCV/**/*", "/llvm/lib/Target/RISCV/**/*.td"
) | git -C $source sparse-checkout set --no-cone --stdin
git -C $source checkout --quiet

$components = @(
    "lld", "LLVM-C", "llvm-headers",
    "llvm-config", "llvm-ar", "llvm-as", "opt", "llvm-link", "lli", "llc",
    "llvm-objcopy", "llvm-readobj", "llvm-dis", "llvm-nm", "llvm-dwarfdump"
)
if ($Architecture -eq "x64") {
    $components += "llvm-objdump", "llvm-ml"
}

$bindings = @(
    "Core", "Support", "IRReader", "Analysis", "Object", "Target",
    "AArch64CodeGen", "AArch64AsmParser", "AArch64Desc", "AArch64Info",
    "X86CodeGen", "X86AsmParser", "X86Desc", "X86Info"
) -join ";"
cmake -S (Join-Path $source "llvm") -B $build -G Ninja `
    "-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_INSTALL_PREFIX=$prefix" `
    "-DCMAKE_C_COMPILER=cl" "-DCMAKE_CXX_COMPILER=cl" `
    "-DLLVM_HOST_TRIPLE=$triple" "-DLLVM_ENABLE_PROJECTS=lld" `
    "-DLLVM_TARGETS_TO_BUILD=AArch64;X86" "-DLLVM_BUILD_LLVM_C_DYLIB=ON" "-DLLVM_DYLIB_COMPONENTS=$bindings" `
    "-DLLVM_INCLUDE_TESTS=OFF" "-DLLVM_INCLUDE_BENCHMARKS=OFF" `
    "-DLLVM_INCLUDE_EXAMPLES=OFF" "-DLLVM_INCLUDE_DOCS=OFF" `
    "-DLLVM_ENABLE_ZLIB=OFF" "-DLLVM_ENABLE_ZSTD=OFF" "-DLLVM_ENABLE_LIBXML2=OFF" `
    "-DLLVM_PARALLEL_LINK_JOBS=1" "-DLLVM_DISTRIBUTION_COMPONENTS=$($components -join ';')"

cmake --build $build --target install-distribution
