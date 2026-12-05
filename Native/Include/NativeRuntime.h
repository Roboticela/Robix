#ifndef ROBIX_NATIVE_RUNTIME_H
#define ROBIX_NATIVE_RUNTIME_H

#include <stddef.h>
#include "NativeAbi.h"
#include "NativeAllocator.h"

#ifdef __cplusplus
extern "C" {
#endif

unsigned ROBIX_NATIVE_CALL ROBIX_NATIVE_RUNTIME_SYMBOL(void);
enum RobixHostedStreams { RobixHostedInput = 1, RobixHostedOutput = 2 };
int ROBIX_NATIVE_CALL rx_RobixHostedStart(unsigned streams);
const char *ROBIX_NATIVE_CALL rx_RobixEnvironmentValue(const char *name);
int ROBIX_NATIVE_CALL rx_RobixReadStandardCharacter(void);
int ROBIX_NATIVE_CALL rx_RobixWriteStandardText(const char *text);

/* Allocations belong to the interpreter and must be freed by its allocator. */
void *ROBIX_NATIVE_CALL rx_interpreter_malloc(size_t bytes);
void ROBIX_NATIVE_CALL rx_interpreter_free(void *address);
ROBIX_NATIVE_NORETURN void ROBIX_NATIVE_CALL rx_interpreter_trap(void);

/* Pin returns an owned handle or NULL. Data borrows the locked process address
   until unpin. Device bus addresses are supplied by the platform DMA mapping. */
void *ROBIX_NATIVE_CALL rx_mem_pin(size_t bytes);
void *ROBIX_NATIVE_CALL rx_mem_pinned_data(void *handle);
void ROBIX_NATIVE_CALL rx_mem_unpin(void *handle);

/* The hosted startup wrapper borrows its exit strings and returns to the CRT. */
void ROBIX_NATIVE_CALL rx_RobixExitStart(unsigned settings);
void ROBIX_NATIVE_CALL rx_RobixExit(unsigned code, const char *name, const char *message, unsigned settings);

#ifdef __cplusplus
}
#endif

#endif
