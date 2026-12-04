/* Opt-in, post-syscall evidence. No guest bytes, results or completion are changed. */
#ifndef ORDER1886_RUNTIME_LOADING_TRACE_H
#define ORDER1886_RUNTIME_LOADING_TRACE_H
#include <stddef.h>
#include <stdint.h>
#define RUNTIME_LOADING_FILE_HISTORY 16
typedef struct {
    const char *api;
    int64_t host_result;
    uintptr_t caller;
} RuntimeLoadingFileCall;
typedef struct {
    RuntimeLoadingFileCall calls[RUNTIME_LOADING_FILE_HISTORY];
    unsigned next, count;
} RuntimeLoadingFileHistory;
typedef void (*RuntimeLoadingOutputHook)(int fd, const void *bytes, size_t length,
                                        uintptr_t caller, uintptr_t frame,
                                        const RuntimeLoadingFileHistory *history);
/* Install before guest threads start; NULL is the normal production default. */
void runtime_file_set_loading_hook(RuntimeLoadingOutputHook hook);
#endif
