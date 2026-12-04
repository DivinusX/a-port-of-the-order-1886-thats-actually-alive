/* Exercise the production file write adapters, not a substitute output sink. */
#undef NDEBUG
#include "../src/runtime_file.c"
#include <assert.h>
#include <signal.h>
static int32_t guest_errno;
int32_t *runtime_errno(void) { return &guest_errno; }
int32_t runtime_guest_errno(int error) { return error; }
uintptr_t runtime_lookup(const RuntimeExport *table,size_t count,const char *name) {
    for (size_t i=0;i<count;++i) if (!strcmp(table[i].name,name)) return (uintptr_t)table[i].function;
    return 0;
}
static unsigned callbacks;
static size_t observed_size;
static void observe(int fd,const void *bytes,size_t length,uintptr_t caller,uintptr_t frame,
                    const RuntimeLoadingFileHistory *history) {
    assert(fd==1 && bytes && length && caller && frame);
    assert(history->count==RUNTIME_LOADING_FILE_HISTORY);
    unsigned last=(history->next+RUNTIME_LOADING_FILE_HISTORY-1)%RUNTIME_LOADING_FILE_HISTORY;
    assert(!strcmp(history->calls[last].api,"posix_fstat"));
    assert(history->calls[last].host_result==-EBADF);
    ++callbacks; observed_size=length;
}
int main(void) {
    typedef int64_t (ABI *Write)(int,const void *,uint64_t);
    Write output=(Write)runtime_file_resolve("write");
    Write kernel=(Write)runtime_file_resolve("sceKernelWrite");
    assert(output && kernel);
    FILE *sink=tmpfile(); assert(sink);
    int saved=dup(1); assert(saved>=0 && dup2(fileno(sink),1)>=0);
    const char message[]="\nEncountered an error:\n:\n";
    assert(output(1,message,sizeof(message)-1)==sizeof(message)-1 && !callbacks);
    runtime_file_set_loading_hook(observe);
    GuestStat status;
    for (unsigned i=0;i<40;++i) assert(posix_fstat(-1,&status)==-1);
    assert(output(1,message,7)==7 && callbacks==1 && observed_size==7);
    assert(output(1,message+7,sizeof(message)-8)==sizeof(message)-8 && callbacks==2);
    assert(output(-1,message,7)==-1 && guest_errno==EBADF && callbacks==2);
    assert((uint32_t)kernel(-1,message,7)==(UINT32_C(0x80020000)|EBADF) && callbacks==2);
    assert(dup2(saved,1)>=0 && close(saved)==0);
    rewind(sink);
    char content[sizeof(message)*2]={0};
    size_t got=fread(content,1,sizeof(content),sink);
    assert(got==2*(sizeof(message)-1));
    assert(!memcmp(content,message,sizeof(message)-1));
    assert(!memcmp(content+sizeof(message)-1,message,sizeof(message)-1));
    assert(!fclose(sink));
#ifndef _WIN32
    /* The diagnostic hook must observe the real partial count, not requested size. */
    int descriptors[2]; assert(pipe(descriptors)==0);
    int flags=fcntl(descriptors[1],F_GETFL); assert(flags>=0);
    assert(fcntl(descriptors[1],F_SETFL,flags|O_NONBLOCK)==0);
    char block[4096]={0};
    while (write(descriptors[1],block,sizeof(block))>0) {}
    assert(errno==EAGAIN);
    assert(read(descriptors[0],block,sizeof(block))==sizeof(block));
    saved=dup(1); assert(saved>=0 && dup2(descriptors[1],1)>=0);
    char large[16384]={0};
    assert(posix_fstat(-1,&status)==-1);
    int64_t written=output(1,large,sizeof(large));
    assert(written>0 && written<(int64_t)sizeof(large) && observed_size==(size_t)written);
    unsigned before=callbacks;
    assert(output(1,large,sizeof(large))==-1 && guest_errno==EAGAIN && callbacks==before);
    assert(dup2(saved,1)>=0 && !close(saved));
    assert(!close(descriptors[0]) && !close(descriptors[1]));
#endif
    runtime_file_set_loading_hook(NULL);
    puts("loading output: bytes, partial writes, errors and bounded file history PASS");
    return 0;
}
