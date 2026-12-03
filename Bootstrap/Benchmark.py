"""Reproducible, workload-specific C and Robix comparison."""
import json
from pathlib import Path
import statistics
import subprocess
import tempfile


def compare(seed, rounds=7, iterations=4_000_000):
    if not 1 <= rounds <= 100 or not 1 <= iterations <= 100_000_000:
        raise ValueError("Rounds must be 1–100 and Iterations must be 1–100000000")
    if not seed.is_file():
        raise ValueError("build the Edition 1 compiler before benchmarking")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        robix = root / "Mix.rx"
        robix.write_text("Function Mix(left: Int32, right: Int32): Int32 { Return left ^ right; }")
        ir = root / "Robix.ll"
        subprocess.run([seed, "--Library", robix, ir], check=True)
        reference = root / "Reference.c"
        reference.write_text("#include <stdint.h>\nuint32_t c_mix(uint32_t a, uint32_t b) { return a ^ b; }\n")
        harness = root / "Measure.c"
        harness.write_text(r"""
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

extern uint32_t robix_mix(uint32_t, uint32_t) __asm__("Robix.Mix");
extern uint32_t c_mix(uint32_t, uint32_t);
typedef uint32_t (*operation)(uint32_t, uint32_t);

static double measure(operation mix, uint32_t count, uint32_t *checksum) {
    uint32_t state = 19, sum = 0;
    const clock_t start = clock();
    for (uint32_t index = 0; index < count; ++index) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        sum += mix(state, index);
    }
    const clock_t end = clock();
    *checksum = sum;
    return start == (clock_t)-1 || end == (clock_t)-1 ? -1.0 :
           1.0e9 * (double)(end - start) / CLOCKS_PER_SEC / count;
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    const uint32_t count = (uint32_t)strtoul(argv[1], 0, 10);
    const int rounds = atoi(argv[2]);
    uint32_t a, b;
    measure(c_mix, count, &a);
    measure(robix_mix, count, &b);
    if (a != b) return 2;
    for (int round = 0; round < rounds; ++round) {
        double c_time, robix_time;
        if (round & 1) {
            c_time = measure(c_mix, count, &a);
            robix_time = measure(robix_mix, count, &b);
        } else {
            robix_time = measure(robix_mix, count, &b);
            c_time = measure(c_mix, count, &a);
        }
        if (a != b || c_time < 0 || robix_time < 0) return 2;
        printf("%.6f %.6f %" PRIu32 "\n", c_time, robix_time, a);
    }
    return 0;
}
""")
        target = subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()
        flags = ["-target", target, "-O2"]
        objects = []
        for source in (reference, ir):
            obj = root / (source.stem + ".o")
            subprocess.run(["clang", *flags, "-c", source, "-o", obj], check=True)
            objects.append(obj)
        app = root / "Measure.exe"
        subprocess.run(["clang", *flags, harness, *objects, "-o", app], check=True)
        results = subprocess.check_output([app, str(iterations), str(rounds)], text=True).splitlines()
        samples = [row.split() for row in results]
        print(json.dumps({
            "Workload": "scalar XOR with matched input stream",
            "Target": target,
            "Compiler": subprocess.check_output(["clang", "--version"], text=True).splitlines()[0],
            "Flags": flags,
            "IterationsPerSample": iterations,
            "Rounds": rounds,
            "Checksum": int(samples[0][2]),
            "CMedianNsPerIteration": statistics.median(float(row[0]) for row in samples),
            "RobixMedianNsPerIteration": statistics.median(float(row[1]) for row in samples),
            "Timing": "in-process clock(), alternating order after warm-up",
            "Scope": "workload-specific measurement including call and loop overhead",
        }, indent=2))
