"""Reproducible, workload-specific C and Robix comparison."""
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

import Layout


WORKLOADS = {
    "Arithmetic": ("Safe", "scalar XOR with matched input stream", "Reference", "Mix"),
    "FunctionCalls": ("Safe", "two helper calls with matched input stream", "Calls", "Calls"),
    "Collections": ("Safe", "collection insertion and lookup", None, None),
    "MemoryAllocation": ("Safe", "allocate and release bounded buffers", None, None),
    "OwnershipAndDestruction": ("Safe", "ownership transfer and deterministic destruction", None, None),
    "NativeInterop": ("LowLevel", "calls across a native ABI", None, None),
    "ScientificComputation": ("Safe", "numerical kernels with reference results", None, None),
    "Concurrency": ("Safe", "bounded work queues and synchronization", None, None),
    "StartupTime": ("Safe", "process startup to a fixed observable operation", None, None),
    "ExecutableSize": ("Safe", "linked size from matched source programs", None, None),
    "CompilerPerformance": ("Safe", "translation time over a fixed source corpus", None, None),
    "MemoryStability": ("Safe", "sustained allocations over a fixed workload", None, None),
    "UncheckedMemory": ("LowLevel", "explicitly unchecked memory operations", None, None),
}


def workload_directory():
    tools = Path(__file__).resolve().parent
    if tools.name == "Toolchain" and Layout.installed(tools.parents[1]):
        return tools / "Benchmarks"
    return tools.parent / "Benchmarks"


def catalog():
    root = workload_directory()
    return {name: {"Safety": safety, "Description": description,
                   "Status": ("Available" if (root / "C" / f"{c_name}.c").is_file() and
                              (root / "Robix" / f"{rx_name}.rx").is_file() else
                              "DevelopmentOnly") if c_name else "Reserved"}
            for name, (safety, description, c_name, rx_name) in WORKLOADS.items()}


def verify_layout(root):
    directory = root / "Benchmarks"
    expected = {directory / "C/Measure.c"}
    for _, _, c_name, rx_name in WORKLOADS.values():
        if c_name:
            expected.update({directory / "C" / f"{c_name}.c", directory / "Robix" / f"{rx_name}.rx"})
    if any(not path.is_file() or path.resolve() != path for path in expected):
        raise ValueError("benchmark workloads require matched C and Robix sources")
    if any(path.name.endswith(".test.rx") or path.suffix == ".rxp" for path in directory.rglob("*")):
        raise ValueError("benchmark assets must stay outside conformance discovery")
    return catalog()


def compare(seed, rounds=7, iterations=4_000_000, workload="Arithmetic"):
    if not 1 <= rounds <= 100 or not 1 <= iterations <= 100_000_000:
        raise ValueError("Rounds must be 1–100 and Iterations must be 1–100000000")
    if not seed.is_file():
        raise ValueError("build the Edition 1 compiler before benchmarking")
    if catalog()[workload]["Status"] != "Available":
        raise ValueError(f"benchmark workload is unavailable: {workload}")
    safety, description, c_name, rx_name = WORKLOADS[workload]
    with tempfile.TemporaryDirectory(prefix="RobixBenchmark-") as tmp:
        root = Path(tmp)
        benchmarks = workload_directory()
        robix = benchmarks / "Robix" / f"{rx_name}.rx"
        reference = benchmarks / "C" / f"{c_name}.c"
        harness = benchmarks / "C/Measure.c"
        ir = root / "Robix.ll"
        subprocess.run([seed, "--Library", robix, ir], check=True)
        target = subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()
        flags = ["-target", target, "-O0" if workload == "FunctionCalls" else "-O2"]
        objects = []
        for source in (reference, ir):
            obj = root / (source.stem + ".o")
            subprocess.run(["clang", *flags, "-c", source, "-o", obj], check=True)
            objects.append(obj)
        app = root / Layout.binary_name("Measure")
        subprocess.run(["clang", *flags, harness, *objects, "-o", app], check=True)
        results = subprocess.check_output([app, str(iterations), str(rounds)], text=True).splitlines()
        samples = [row.split() for row in results]
        compiler_root = Layout.managed_installation(Path(__file__).resolve().parent) or seed.parent
        robix_version = json.loads(subprocess.check_output(
            [Layout.tool(compiler_root, "Robixc"), "--Version", "--Json"], cwd=root, timeout=30))
        return {
            "Workload": description,
            "WorkloadId": workload,
            "Safety": safety,
            "Target": target,
            "Compiler": subprocess.check_output(["clang", "--version"], text=True).splitlines()[0],
            "RobixToolchain": robix_version,
            "SeedSha256": hashlib.sha256(seed.read_bytes()).hexdigest(),
            "Flags": flags,
            "IterationsPerSample": iterations,
            "Rounds": rounds,
            "Checksum": int(samples[0][2]),
            "CMedianNsPerIteration": statistics.median(float(row[0]) for row in samples),
            "RobixMedianNsPerIteration": statistics.median(float(row[1]) for row in samples),
            "Timing": "monotonic elapsed time, alternating order after warm-up",
            "Scope": "workload-specific measurement including call and loop overhead",
        }
