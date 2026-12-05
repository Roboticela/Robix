"""Test the hosted allocator and the replaceable freestanding allocator ABI."""
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    header = ROOT / "Native/Include"
    source = work / "Allocation.c"
    source.write_text("""#include <assert.h>
#include <stdlib.h>
#include "NativeRuntime.h"

typedef struct Counter {
    const RobixAllocator *host;
    unsigned acquired, released, acquired_events, released_events;
    int fail;
} Counter;

static void *ROBIX_NATIVE_CALL acquire(void *value, size_t bytes, size_t alignment) {
    Counter *counter = value;
    if (counter->fail) return NULL;
    ++counter->acquired;
    return counter->host->allocate(counter->host->context, bytes, alignment);
}

static void ROBIX_NATIVE_CALL release(void *value, void *data, size_t bytes, size_t alignment) {
    Counter *counter = value;
    ++counter->released;
    counter->host->release(counter->host->context, data, bytes, alignment);
}

static void ROBIX_NATIVE_CALL observe(void *value, const void *data, size_t bytes,
                                      size_t alignment, int acquiring) {
    Counter *counter = value;
    assert(data && bytes && ((uintptr_t)data % alignment) == 0);
    if (acquiring) ++counter->acquired_events;
    else ++counter->released_events;
}

int main(void) {
    const RobixAllocator *host = rx_host_allocator();
    Counter counter = {host, 0, 0, 0, 0, 0};
    RobixAllocationBudget budget = {96, 0, 0};
    RobixAllocator allocator = {ROBIX_ALLOCATOR_ABI_VERSION, sizeof(RobixAllocator), &counter,
                                acquire, release, &budget, observe};
    RobixAllocator other = allocator;
    RobixAllocation data = {0}, moved = {0}, independent = {0};
    RobixSharedAllocation shared = {{0}, 0};
    assert(rx_allocate_storage(&allocator, 32, 64, &data) == RobixAllocationOk);
    assert((uintptr_t)data.data % 64 == 0 && data.bytes == 32 && data.owner == &allocator);
    ((unsigned char *)data.data)[0] = 42;
    void *previous = data.data;
    assert(rx_release_storage(&other, &data) == RobixAllocationWrongOwner && counter.released == 0);
    assert(rx_resize_storage(&other, 64, 64, &data) == RobixAllocationWrongOwner);
    assert(rx_resize_storage(&allocator, 65, 64, &data) == RobixAllocationLimit);
    counter.fail = 1;
    assert(rx_resize_storage(&allocator, 64, 64, &data) == RobixAllocationUnavailable);
    assert(data.data == previous && data.bytes == 32 && budget.live == 32);
    counter.fail = 0;
    assert(rx_resize_storage(&allocator, 64, 128, &data) == RobixAllocationOk);
    assert(((unsigned char *)data.data)[0] == 42 && (uintptr_t)data.data % 128 == 0);
    assert(budget.live == 64 && budget.peak == 96 && counter.released == 1);
    assert(rx_move_storage(&moved, &data) == RobixAllocationOk && !data.data);
    assert(rx_share_storage(&shared, &moved) == RobixAllocationOk && !moved.owner);
    assert(rx_retain_storage(&shared) == RobixAllocationOk);
    assert(rx_drop_storage(&shared) == RobixAllocationOk && budget.live == 64);
    assert(rx_drop_storage(&shared) == RobixAllocationOk && !budget.live);
    assert(rx_drop_storage(&shared) == RobixAllocationInvalid);
    assert(counter.acquired == 2 && counter.released == 2);
    assert(counter.acquired_events == 2 && counter.released_events == 2);
    assert(rx_allocate_storage(&allocator, 0, 64, &data) == RobixAllocationOk && !data.data);
    assert(rx_allocate_storage(&allocator, SIZE_MAX, 64, &data) == RobixAllocationOverflow);
    assert(rx_allocate_storage(&allocator, 1, 3, &data) == RobixAllocationInvalid && !data.owner);
    --other.descriptor_bytes;
    assert(rx_allocate_storage(&other, 1, 1, &data) == RobixAllocationInvalid);
    ++other.descriptor_bytes;
    ++other.abi_version;
    assert(rx_allocate_storage(&other, 1, 1, &data) == RobixAllocationInvalid);
    void *manual = malloc(10);
    assert(manual);
    assert(rx_allocate_storage(host, 10, 1, &independent) == RobixAllocationOk);
    free(manual);
    assert(rx_resize_storage(host, 0, 1, &independent) == RobixAllocationOk && !independent.owner);
    return 0;
}
""", encoding="ascii")
    output = work / ("Allocation.exe" if os.name == "nt" else "Allocation")
    subprocess.run(["clang", "-std=c11", "-I", header, source, build / "Host.o", "-o", output],
                   check=True, timeout=45)
    subprocess.run([output], check=True, timeout=30)

    freestanding = work / "Freestanding.c"
    freestanding.write_text("""#include "NativeAllocator.h"
_Alignas(64) static unsigned char arena[64];
static int in_use;
static void *ROBIX_NATIVE_CALL allocate(void *context, size_t bytes, size_t alignment) {
    if (in_use || bytes > sizeof(arena) || alignment > 64) return NULL;
    in_use = 1;
    return context;
}
static void ROBIX_NATIVE_CALL release(void *context, void *address, size_t bytes, size_t alignment) {
    (void)bytes;
    (void)alignment;
    if (address == context) in_use = 0;
}
int exercise(void) {
    static const RobixAllocator allocator = {ROBIX_ALLOCATOR_ABI_VERSION, sizeof(RobixAllocator), arena,
                                             allocate, release, NULL, NULL};
    RobixAllocation item = {0};
    if (rx_allocate_storage(&allocator, 4, 64, &item) != RobixAllocationOk) return 1;
    ((volatile unsigned char *)item.data)[0] = 42;
    return rx_release_storage(&allocator, &item) != RobixAllocationOk;
}
""", encoding="ascii")
    for triple in ("x86_64-unknown-none-elf", "aarch64-none-elf"):
        native = work / (triple + ".o")
        subprocess.run(["clang", "-target", triple, "-O2", "-ffreestanding", "-std=c11", "-I", header,
                        "-c", freestanding, "-o", native], check=True, timeout=30)
        assert not subprocess.check_output(["llvm-nm", "--undefined-only", native], text=True, timeout=30).strip()
    native = work / "Freestanding.o"
    subprocess.run(["clang", "-O2", "-ffreestanding", "-std=c11", "-I", header,
                    "-c", freestanding, "-o", native], check=True, timeout=30)
    runner = work / "Runner.c"
    runner.write_text("int exercise(void); int main(void) { return exercise() || exercise(); }\n", encoding="ascii")
    subprocess.run(["clang", runner, native, "-o", output], check=True, timeout=45)
    subprocess.run([output], check=True, timeout=30)


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Hosted and freestanding allocator contracts verified.")
