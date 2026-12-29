/* Issue #40: the real NID resolver must preserve explicit dialog completion.
 * Save directory contents and restoration are covered by test_savedata_restore.c. */
#undef NDEBUG
#include "../src/runtime_services.c"
#include <assert.h>

/* Link runtime.c's production runtime_symbol/runtime_lookup, not a name-only test
 * resolver. Unrelated subsystem entry points are traps, never success fallbacks. */
#define UNUSED_RESOLVER(name) uintptr_t name(const char *nid) { (void)nid; abort(); }
UNUSED_RESOLVER(runtime_mutex_resolve)
UNUSED_RESOLVER(runtime_thread_resolve)
UNUSED_RESOLVER(runtime_content_resolve)
UNUSED_RESOLVER(runtime_time_resolve)
UNUSED_RESOLVER(runtime_sema_resolve)
UNUSED_RESOLVER(runtime_event_flag_resolve)
UNUSED_RESOLVER(runtime_rwlock_resolve)
UNUSED_RESOLVER(runtime_memory_resolve)
UNUSED_RESOLVER(runtime_kernel_resolve)
UNUSED_RESOLVER(runtime_ajm_resolve)
UNUSED_RESOLVER(runtime_videodec_resolve)
UNUSED_RESOLVER(runtime_audio_resolve)
UNUSED_RESOLVER(runtime_pad_resolve)
UNUSED_RESOLVER(runtime_rtc_resolve)
UNUSED_RESOLVER(runtime_savedata_resolve)
UNUSED_RESOLVER(runtime_file_resolve)
UNUSED_RESOLVER(ps4gpu_resolve)
void ps4gpu_shutdown(void) { abort(); }
#undef UNUSED_RESOLVER
#define UNUSED_REPORT(name) void name(void) { abort(); }
UNUSED_REPORT(runtime_thread_report)
UNUSED_REPORT(runtime_mutex_report)
UNUSED_REPORT(runtime_rwlock_report)
UNUSED_REPORT(runtime_sema_report)
UNUSED_REPORT(runtime_event_flag_report)
UNUSED_REPORT(runtime_content_report)
UNUSED_REPORT(runtime_memory_report)
UNUSED_REPORT(runtime_ajm_report)
UNUSED_REPORT(runtime_audio_report)
UNUSED_REPORT(runtime_pad_report)
UNUSED_REPORT(runtime_savedata_report)
UNUSED_REPORT(runtime_file_report)
#undef UNUSED_REPORT
int ps4gpu_text_input_begin(const char *text,const char *prompt) { (void)text; (void)prompt; abort(); }
int ps4gpu_text_input_poll(char *text,uint64_t size) { (void)text; (void)size; abort(); }
int ps4gpu_choice_begin(const char *title,const char *const *items,const char *const *images,int count,int focus) {
    (void)title; (void)items; (void)images; (void)count; (void)focus; abort();
}
int ps4gpu_choice_poll(void) { abort(); }
int64_t runtime_file_open(const char *path,int flags,int mode) { (void)path; (void)flags; (void)mode; abort(); }
int64_t runtime_file_read(int fd,void *buffer,uint64_t size) { (void)fd; (void)buffer; (void)size; abort(); }
int64_t runtime_file_close(int fd) { (void)fd; abort(); }
int runtime_savedata_param(int32_t user,const char *dir,void *param) { (void)user; (void)dir; (void)param; abort(); }
int runtime_savedata_icon(int32_t user,const char *dir,char *out,size_t size) {
    (void)user; (void)dir; (void)out; (void)size; abort();
}

typedef int32_t (ABI *NoArg)(void);
typedef int32_t (ABI *Open)(const unsigned char *);
typedef int32_t (ABI *Progress)(uint32_t,uint32_t);
typedef int32_t (ABI *Caption)(uint32_t,const char *);
typedef int32_t (ABI *Result)(unsigned char *);
static uintptr_t resolve(const char *nid,const char *symbol) {
    const char *actual=runtime_symbol(nid);
    assert(actual && !strcmp(actual,symbol));
    uintptr_t function=runtime_services_resolve(nid);
    assert(function);
    return function;
}

int main(void) {
    NoArg common=(NoArg)resolve("uoUpLGNkygk#libSceCommonDialog","sceCommonDialogInitialize");
    NoArg initialize=(NoArg)resolve("lDqxaY1UbEo#libSceMsgDialog","sceMsgDialogInitialize");
    Open open=(Open)resolve("b06Hh0DPEaE#libSceMsgDialog","sceMsgDialogOpen");
    NoArg status=(NoArg)resolve("6fIC3XKt2k0#libSceMsgDialog","sceMsgDialogUpdateStatus");
    NoArg close=(NoArg)resolve("HTrcDKlFKuM#libSceMsgDialog","sceMsgDialogClose");
    NoArg terminate=(NoArg)resolve("ePw-kqZmelo#libSceMsgDialog","sceMsgDialogTerminate");
    Progress progress=(Progress)resolve("wTpfglkmv34#libSceMsgDialog","sceMsgDialogProgressBarSetValue");
    Caption caption=(Caption)resolve("6H-71OdrpXM#libSceMsgDialog","sceMsgDialogProgressBarSetMsg");
    assert(open==trace_msg_open && status==trace_msg_status && close==trace_msg_close);
    assert(!runtime_services_resolve("unknown#libSceMsgDialog"));
    unsigned char param[128]={0}, result[64]={0};
    param[56]=2;
    assert(common()==0 && status()==0);
    assert(open(param)==DIALOG_NOT_INITIALIZED);
    assert(initialize()==0 && status()==1);
    assert(initialize()==(int32_t)0x80B80004);
    assert(open(NULL)==DIALOG_ARG_NULL && status()==1);
    assert(open(param)==0 && status()==DIALOG_RUNNING);
    /* The first caption call is sampled: diagnostics must not read its text. */
    const char *unreadable_text=(const char *)(uintptr_t)1;
    assert(caption(0,unreadable_text)==0);
    assert(caption(1,unreadable_text)==DIALOG_PARAM_INVALID);
    assert(caption(0,NULL)==0);
    assert(caption(0,"Loading")==0 && caption(1,"Loading")==DIALOG_PARAM_INVALID);
    assert(progress(1,50)==DIALOG_PARAM_INVALID);
    assert(progress(0,100)==0);
    for (int i=0;i<10000;++i) assert(status()==DIALOG_RUNNING);
    assert(trace_msg_result(result)==DIALOG_NOT_FINISHED);
    assert(close()==0 && status()==DIALOG_FINISHED);
    assert(trace_msg_result(result)==0);
    uint32_t value;
    memcpy(&value,result+4,4); assert(value==0); /* no fabricated user response */
    assert(close()==DIALOG_NOT_RUNNING && progress(0,100)==DIALOG_NOT_RUNNING);
    assert(caption(0,unreadable_text)==DIALOG_NOT_RUNNING);
    assert(terminate()==0 && status()==0 && terminate()==DIALOG_NOT_INITIALIZED);
    assert(initialize()==0);
    param[56]=1;
    assert(open(param)==0 && status()==DIALOG_FINISHED);
    assert(trace_msg_result(result)==0);
    memcpy(&value,result+4,4); assert(value==1); /* existing immediate message policy */
    assert(terminate()==0);

    NoArg save_initialize=(NoArg)resolve("s9e3+YpRnzw#libSceSaveDataDialog","sceSaveDataDialogInitialize");
    Open save_open_call=(Open)resolve("4tPhsP6FpDI#libSceSaveDataDialog","sceSaveDataDialogOpen");
    NoArg save_get_status=(NoArg)resolve("ERKzksauAJA#libSceSaveDataDialog","sceSaveDataDialogGetStatus");
    NoArg save_update=(NoArg)resolve("KK3Bdg1RWK0#libSceSaveDataDialog","sceSaveDataDialogUpdateStatus");
    NoArg save_close_call=(NoArg)resolve("fH46Lag88XY#libSceSaveDataDialog","sceSaveDataDialogClose");
    NoArg save_terminate=(NoArg)resolve("YuH2FA7azqQ#libSceSaveDataDialog","sceSaveDataDialogTerminate");
    NoArg ready=(NoArg)resolve("en7gNVnh878#libSceSaveDataDialog","sceSaveDataDialogIsReadyToDisplay");
    Progress save_progress_call=(Progress)resolve("hay1CfTmLyA#libSceSaveDataDialog","sceSaveDataDialogProgressBarSetValue");
    Result get_result=(Result)resolve("yEiJ-qqr6Cg#libSceSaveDataDialog","sceSaveDataDialogGetResult");
    assert(save_get_status==save_update && save_get_status==trace_save_status);
    memset(param,0,sizeof(param));
    param[52]=5;
    void *user_data=param;
    memcpy(param+112,&user_data,sizeof(user_data));
    assert(save_open_call(NULL)==DIALOG_ARG_NULL);
    assert(save_open_call(param)==DIALOG_NOT_INITIALIZED);
    assert(save_initialize()==0 && ready()==1);
    assert(save_open_call(param)==0 && save_update()==DIALOG_RUNNING);
    assert(save_progress_call(1,50)==DIALOG_PARAM_INVALID);
    assert(save_progress_call(0,100)==0);
    for (int i=0;i<10000;++i) assert(save_get_status()==DIALOG_RUNNING);
    memset(result,0,sizeof(result));
    assert(get_result(result)==DIALOG_NOT_FINISHED);
    assert(save_close_call()==0 && save_update()==DIALOG_FINISHED);
    assert(get_result(NULL)==DIALOG_ARG_NULL && get_result(result)==0);
    memcpy(&value,result,4); assert(value==5);
    memcpy(&value,result+4,4); assert(value==0);
    memcpy(&value,result+8,4); assert(value==0);
    void *returned_user_data=NULL;
    memcpy(&returned_user_data,result+32,sizeof(returned_user_data));
    assert(returned_user_data==user_data);
    assert(save_close_call()==DIALOG_NOT_RUNNING);

    /* An empty list is canceled, not silently accepted as a successful load. */
    param[52]=1;
    assert(save_open_call(param)==0 && save_update()==DIALOG_FINISHED);
    assert(get_result(result)==0);
    memcpy(&value,result+4,4); assert(value==SAVE_RESULT_CANCELED);
    memcpy(&value,result+8,4); assert(value==0);
    assert(save_terminate()==0 && save_get_status()==0);
    assert(save_terminate()==DIALOG_NOT_INITIALIZED);
    puts("issue40 production dialog resolver test: ok");
    return 0;
}
