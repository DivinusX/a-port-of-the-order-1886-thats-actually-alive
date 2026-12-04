/* Loader-only, opt-in output evidence. Included by probe.c and the CPU fixture. */
#ifndef ORDER1886_RUNTIME_LOADING_DIAGNOSTICS_H
#define ORDER1886_RUNTIME_LOADING_DIAGNOSTICS_H
#include "runtime.h"
#include "runtime_loading_trace.h"
#include "runtime_save_trace.h"
#include <inttypes.h>
#include <string.h>
static uintptr_t loading_image_base;
static uint64_t loading_image_size;
/* Diagnostic frame-pointer walk, not an unwinder: absent/omitted frames terminate
 * it. Read faults recover through the loader's existing speculative-read path. */
static int loading_frame(uintptr_t address,uintptr_t frame[2]) {
    sigjmp_buf recover;
    sigjmp_buf *previous=runtime_fault_recover;
    if (sigsetjmp(recover,1)) { runtime_fault_recover=previous; return 0; }
    runtime_fault_recover=&recover;
    /* The signal/exception handler observes this TLS slot asynchronously. Keep
     * its installation/restoration on opposite sides of the faulting loads. */
    __asm__ volatile("" ::: "memory");
    memcpy(frame,(const void *)address,2*sizeof(uintptr_t));
    __asm__ volatile("" ::: "memory");
    runtime_fault_recover=previous;
    return 1;
}
static void loading_output(int fd,const void *bytes,size_t length,uintptr_t caller,
                           uintptr_t frame,const RuntimeLoadingFileHistory *history) {
    static unsigned reports;
    static _Thread_local unsigned matched[2];
    static const char prefix[]="\nEncountered an error:";
    if (__atomic_load_n(&reports,__ATOMIC_RELAXED)>=8) return;
    const unsigned char *p=bytes;
    unsigned *at=&matched[fd-1];
    for (size_t i=0;i<length;++i) {
        if (p[i]==(unsigned char)prefix[*at]) ++*at;
        else *at=p[i]=='\n' ? 1 : 0;
        if (*at!=sizeof(prefix)-1) continue;
        *at=0;
        unsigned report=__atomic_fetch_add(&reports,1,__ATOMIC_RELAXED);
        if (report>=8) return;
        const uint64_t thread=runtime_save_trace_thread();
        const uintptr_t base=loading_image_base;
        fprintf(stderr,"\nLoadingTrace: error_prefix=%u thread=%llu monotonic_ns=%llu "
                "image_base=0x%" PRIxPTR " image_size=0x%" PRIx64 " write_return=0x%" PRIxPTR
                " (prefix only; not proof of an empty error or failure cause)\n",
                report+1,(unsigned long long)thread,(unsigned long long)runtime_save_trace_ns(),
                base,loading_image_size,caller);
        for (unsigned j=0;j<history->count;++j) {
            unsigned slot=(history->next+RUNTIME_LOADING_FILE_HISTORY-history->count+j)%RUNTIME_LOADING_FILE_HISTORY;
            const RuntimeLoadingFileCall *call=&history->calls[slot];
            fprintf(stderr,"LoadingTrace: error_prefix=%u thread=%llu file_api=%s host_result=%lld "
                    "return=0x%" PRIxPTR "\n",report+1,(unsigned long long)thread,
                    call->api,(long long)call->host_result,call->caller);
        }
        for (unsigned j=0;j<16 && frame && !(frame&(sizeof(uintptr_t)-1));++j) {
            uintptr_t next[2];
            if (!loading_frame(frame,next)) break;
            if (next[1]>=base && next[1]-base<loading_image_size)
                fprintf(stderr,"LoadingTrace: error_prefix=%u thread=%llu frame_pointer_candidate=%u "
                        "guest_rva=0x%" PRIxPTR "\n",report+1,(unsigned long long)thread,j,next[1]-base);
            if (next[0]<=frame || next[0]-frame>1024*1024) break;
            frame=next[0];
        }
        fflush(stderr);
    }
}
#endif
