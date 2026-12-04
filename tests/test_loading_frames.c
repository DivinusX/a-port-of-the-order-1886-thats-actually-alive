/* CPU-only direct exercise of the production loader diagnostic callback. */
#define _GNU_SOURCE
#undef NDEBUG
#include <signal.h>
#include <unistd.h>
#include "../src/runtime_loading_diagnostics.h"
#include <assert.h>
__thread sigjmp_buf *runtime_fault_recover;
static void recover_read(int signal) {
    (void)signal;
    assert(runtime_fault_recover);
    siglongjmp(*runtime_fault_recover,1);
}
int main(void) {
    struct sigaction action={0},previous;
    action.sa_handler=recover_read;
    sigemptyset(&action.sa_mask);
    assert(!sigaction(SIGSEGV,&action,&previous));
    sigjmp_buf outer;
    runtime_fault_recover=&outer;
    uintptr_t result[2];
    assert(!loading_frame(4096,result) && runtime_fault_recover==&outer);
    runtime_fault_recover=NULL;
    uintptr_t chain[4]={0};
    loading_image_base=0x10000000;
    loading_image_size=0x10000;
    chain[0]=(uintptr_t)&chain[2]; chain[1]=loading_image_base+0x1234;
    chain[2]=0; chain[3]=loading_image_base+0x5678;
    RuntimeLoadingFileHistory history={0};
    history.count=1; history.next=1;
    history.calls[0]=(RuntimeLoadingFileCall){"fixture_read",-5,0x123};
    FILE *sink=tmpfile(); assert(sink);
    int saved=dup(2); assert(saved>=0 && dup2(fileno(sink),2)>=0);
    loading_output(1,"\nEncountered ",13,0xabc,(uintptr_t)chain,&history);
    assert(ftell(sink)==0);
    loading_output(1,"an error:",9,0xabc,(uintptr_t)chain,&history);
    for (unsigned i=0;i<20;++i)
        loading_output(1,"\nEncountered an error:",22,0xabc,4096,&history);
    assert(dup2(saved,2)>=0 && !close(saved));
    rewind(sink);
    char bytes[16384]={0}; size_t size=fread(bytes,1,sizeof(bytes)-1,sink);
    assert(size>0 && size<sizeof(bytes)-1 && !fclose(sink));
    assert(strstr(bytes,"error_prefix=1 ") && strstr(bytes,"error_prefix=8 "));
    assert(!strstr(bytes,"error_prefix=9 "));
    assert(strstr(bytes,"guest_rva=0x1234") && strstr(bytes,"guest_rva=0x5678"));
    assert(strstr(bytes,"host_result=-5") && strstr(bytes,"prefix only"));
    assert(!runtime_fault_recover);
    assert(!sigaction(SIGSEGV,&previous,NULL));
    puts("loading frames: fragmented prefix, bounded sampling, mapped frames and read-fault recovery PASS");
    return 0;
}
