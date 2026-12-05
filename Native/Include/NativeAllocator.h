#ifndef ROBIX_NATIVE_ALLOCATOR_H
#define ROBIX_NATIVE_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>
#include "NativeAbi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ROBIX_ALLOCATOR_ABI_VERSION 1u

typedef enum RobixAllocationStatus {
    RobixAllocationOk = 0,
    RobixAllocationInvalid = 1,
    RobixAllocationUnavailable = 2,
    RobixAllocationOverflow = 3,
    RobixAllocationLimit = 4,
    RobixAllocationWrongOwner = 5
} RobixAllocationStatus;

typedef void *(ROBIX_NATIVE_CALL *RobixAllocateStorage)(void *context, size_t bytes, size_t alignment);
typedef void (ROBIX_NATIVE_CALL *RobixReleaseStorage)(void *context, void *address, size_t bytes, size_t alignment);
typedef void (ROBIX_NATIVE_CALL *RobixAllocationEvent)(void *context, const void *address,
                                                     size_t bytes, size_t alignment, int acquiring);

typedef struct RobixAllocationBudget {
    size_t limit;
    size_t live;
    size_t peak;
} RobixAllocationBudget;

typedef struct RobixAllocator {
    uint32_t abi_version;
    size_t descriptor_bytes;
    void *context;
    RobixAllocateStorage allocate;
    RobixReleaseStorage release;
    RobixAllocationBudget *budget;
    RobixAllocationEvent event;
} RobixAllocator;

typedef struct RobixAllocation {
    void *data;
    size_t bytes;
    size_t alignment;
    const RobixAllocator *owner;
} RobixAllocation;

static inline int rx_allocator_compatible(const RobixAllocator *allocator) {
    return allocator && allocator->abi_version == ROBIX_ALLOCATOR_ABI_VERSION &&
           allocator->descriptor_bytes == sizeof(*allocator) && allocator->allocate && allocator->release;
}

static inline RobixAllocationStatus rx_allocate_storage(const RobixAllocator *allocator, size_t bytes,
                                                          size_t alignment, RobixAllocation *result) {
    if (!rx_allocator_compatible(allocator) || !result || result->owner || result->data ||
        !alignment || (alignment & (alignment - 1))) return RobixAllocationInvalid;
    if (!bytes) return RobixAllocationOk;
    if (bytes > SIZE_MAX - (alignment - 1)) return RobixAllocationOverflow;

    RobixAllocationBudget *budget = allocator->budget;
    if (budget && (budget->live > budget->limit || bytes > budget->limit - budget->live))
        return RobixAllocationLimit;
    void *data = allocator->allocate(allocator->context, bytes, alignment);
    if (!data) return RobixAllocationUnavailable;
    if ((uintptr_t)data & (alignment - 1)) {
        allocator->release(allocator->context, data, bytes, alignment);
        return RobixAllocationInvalid;
    }
    result->data = data;
    result->bytes = bytes;
    result->alignment = alignment;
    result->owner = allocator;
    if (budget) {
        budget->live += bytes;
        if (budget->live > budget->peak) budget->peak = budget->live;
    }
    if (allocator->event) allocator->event(allocator->context, data, bytes, alignment, 1);
    return RobixAllocationOk;
}

static inline RobixAllocationStatus rx_release_storage(const RobixAllocator *allocator, RobixAllocation *allocation) {
    if (!rx_allocator_compatible(allocator) || !allocation) return RobixAllocationInvalid;
    if (!allocation->data && !allocation->owner) return RobixAllocationOk;
    if (allocation->owner != allocator) return RobixAllocationWrongOwner;
    RobixAllocation prior = *allocation;
    RobixAllocation empty = {0};
    *allocation = empty;
    if (allocator->event) allocator->event(allocator->context, prior.data, prior.bytes, prior.alignment, 0);
    allocator->release(allocator->context, prior.data, prior.bytes, prior.alignment);
    if (allocator->budget) allocator->budget->live -= prior.bytes;
    return RobixAllocationOk;
}

static inline RobixAllocationStatus rx_resize_storage(const RobixAllocator *allocator, size_t bytes,
                                                        size_t alignment, RobixAllocation *allocation) {
    if (!rx_allocator_compatible(allocator) || !allocation ||
        !alignment || (alignment & (alignment - 1))) return RobixAllocationInvalid;
    if (allocation->owner && allocation->owner != allocator) return RobixAllocationWrongOwner;
    if (!bytes) return rx_release_storage(allocator, allocation);
    if (bytes == allocation->bytes && alignment == allocation->alignment) return RobixAllocationOk;
    RobixAllocation next = {0};
    RobixAllocationStatus status = rx_allocate_storage(allocator, bytes, alignment, &next);
    if (status != RobixAllocationOk) return status;
    const size_t copy = bytes < allocation->bytes ? bytes : allocation->bytes;
    for (size_t offset = 0; offset < copy; ++offset)
        ((unsigned char *)next.data)[offset] = ((const unsigned char *)allocation->data)[offset];
    rx_release_storage(allocator, allocation);
    *allocation = next;
    return RobixAllocationOk;
}

static inline RobixAllocationStatus rx_move_storage(RobixAllocation *destination, RobixAllocation *source) {
    if (!destination || !source || destination == source || destination->owner || destination->data)
        return RobixAllocationInvalid;
    *destination = *source;
    RobixAllocation empty = {0};
    *source = empty;
    return RobixAllocationOk;
}

/* Optional shared ownership. Serialize access to this handle when sharing it between threads. */
typedef struct RobixSharedAllocation {
    RobixAllocation allocation;
    size_t references;
} RobixSharedAllocation;

static inline RobixAllocationStatus rx_share_storage(RobixSharedAllocation *shared, RobixAllocation *source) {
    if (!shared || shared->references || !source || !source->owner || !source->data)
        return RobixAllocationInvalid;
    RobixAllocationStatus status = rx_move_storage(&shared->allocation, source);
    if (status == RobixAllocationOk) shared->references = 1;
    return status;
}

static inline RobixAllocationStatus rx_retain_storage(RobixSharedAllocation *shared) {
    if (!shared || !shared->references) return RobixAllocationInvalid;
    if (shared->references == SIZE_MAX) return RobixAllocationOverflow;
    ++shared->references;
    return RobixAllocationOk;
}

static inline RobixAllocationStatus rx_drop_storage(RobixSharedAllocation *shared) {
    if (!shared || !shared->references) return RobixAllocationInvalid;
    if (--shared->references) return RobixAllocationOk;
    return rx_release_storage(shared->allocation.owner, &shared->allocation);
}

/* Provided by the hosted runtime. Freestanding code supplies a descriptor of its own. */
const RobixAllocator *ROBIX_NATIVE_CALL rx_host_allocator(void);

#ifdef __cplusplus
}
#endif

#endif
