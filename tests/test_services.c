/* System services contracts: dialogs (progress bars run until closed), PlayGo, trophies. */
#undef NDEBUG /* the checks are asserts; release builds define NDEBUG */
#include "../src/runtime_services.c"
#include <assert.h>

uintptr_t runtime_lookup(const RuntimeExport *table, size_t count, const char *nid) { (void)table; (void)count; (void)nid; return 0; }
int ps4gpu_text_input_begin(const char *text, const char *prompt) { (void)text; (void)prompt; return 0; }
int ps4gpu_text_input_poll(char *text, uint64_t size) { (void)text; (void)size; return 0; }
/* Fake read-only /app0 virtual filesystem for deterministic PlayGo tests (data==NULL denotes directory). */
typedef struct {
    const char *path;
    const unsigned char *data;
    size_t size;
} MockFile;
static const MockFile *mock_files=NULL;
static size_t mock_file_count=0;
static size_t mock_read_step=0;        /* 0 = unlimited; >0 = cap bytes per read() to test partial reads */
static int mock_fail_read_after=-1;    /* >=0 = return -5 (-EIO) once pos >= threshold */
static struct { int used; size_t idx; size_t pos; } mock_fds[16];
static void mock_fs_set(const MockFile *files, size_t count) {
    mock_files=files; mock_file_count=count;
    mock_read_step=0; mock_fail_read_after=-1;
    memset(mock_fds,0,sizeof(mock_fds));
}
int64_t runtime_file_open(const char *path, int flags, int mode) {
    (void)mode;
    if (!path || !mock_files) return -1;
    for (size_t i=0;i<mock_file_count;++i) {
        if (!strcmp(mock_files[i].path,path)) {
            if ((flags & 0x20000) && mock_files[i].data!=NULL) return -20; /* -ENOTDIR */
            for (int fd=3;fd<16;++fd) {
                if (!mock_fds[fd].used) {
                    mock_fds[fd].used=1; mock_fds[fd].idx=i; mock_fds[fd].pos=0;
                    return fd;
                }
            }
            return -1;
        }
    }
    return -1;
}
int64_t runtime_file_read(int fd, void *buffer, uint64_t size) {
    if (fd<3 || fd>=16 || !mock_fds[fd].used || !buffer) return -1;
    const MockFile *f=&mock_files[mock_fds[fd].idx];
    if (f->data==NULL) return -21; /* -EISDIR */
    if (mock_fail_read_after>=0 && mock_fds[fd].pos>=(size_t)mock_fail_read_after) return -5;
    if (mock_fds[fd].pos>=f->size) return 0;
    size_t avail=f->size-mock_fds[fd].pos;
    size_t n=(size_t)size<avail ? (size_t)size : avail;
    if (mock_read_step>0 && n>mock_read_step) n=mock_read_step;
    if (n) memcpy(buffer,f->data+mock_fds[fd].pos,n);
    mock_fds[fd].pos+=n;
    return (int64_t)n;
}
int64_t runtime_file_close(int fd) {
    if (fd<3 || fd>=16 || !mock_fds[fd].used) return -1;
    mock_fds[fd].used=0;
    return 0;
}
static int choice_next=-1;
int ps4gpu_choice_begin(const char *title, const char *const *items, const char *const *images, int count, int focus) { (void)title; (void)items; (void)images; (void)focus; return count>0; }
int ps4gpu_choice_poll(void) { return choice_next; }
int runtime_savedata_param(int32_t user, const char *dir, void *param) { (void)user; (void)dir; (void)param; return -1; }
int runtime_savedata_icon(int32_t user, const char *dir, char *out, size_t size) { (void)user; (void)dir; (void)out; (void)size; return -1; }
static ABI void keyboard_event(void *arg,const void *event) { (void)arg; (void)event; abort(); }

static void set_language(const char *value) {
#ifdef _WIN32
    assert(_putenv_s("ORDER1886_LANGUAGE",value ? value : "")==0);
#else
    assert((value ? setenv("ORDER1886_LANGUAGE",value,1) : unsetenv("ORDER1886_LANGUAGE"))==0);
#endif
}

/* Concurrency regression for playgo_lock: every PlayGo entry point must return the same
   deterministic result under parallel callers as under serial ones (review hardening, f9c397a).
   Returns nonzero in the (void *) result if any call deviated. */
static void *playgo_conc_worker(void *arg) {
    const int32_t handle = *(const int32_t *)arg;
    static const uint16_t valid[4]={0,1,42,99}, invalid[1]={100};
    int8_t loci[4];
    uint64_t progress[4], eta=0;
    int bad=0;
    for (int i=0;i<250;++i) {
        bad |= playgo_locus(handle,valid,4,loci)!=0 || loci[0]!=3 || loci[3]!=3;
        bad |= playgo_progress(handle,valid,4,progress)!=0 || progress[0]!=1;
        bad |= playgo_eta(handle,valid,4,&eta)!=0 || eta!=0;
        bad |= playgo_prefetch(handle,valid,4,3)!=0;
        bad |= playgo_locus(handle,invalid,1,loci)!=PLAYGO_BAD_CHUNK;
        bad |= playgo_eta(handle,invalid,1,&eta)!=PLAYGO_BAD_CHUNK;
        bad |= playgo_prefetch(handle,invalid,1,3)!=PLAYGO_BAD_CHUNK;
    }
    return (void *)(intptr_t)bad;
}

int main(void) {
    unsigned char param[128]={0}, result[64]={0}; /* the game zeroes the pointers it does not want */
    uint32_t value;

    int32_t (ABI *get_param)(int32_t, int32_t *)=system_param;
    int32_t lang=-1;
    assert(get_param(1,NULL)==SYSTEM_PARAMETER);
    set_language(NULL);
    assert(get_param(1,&lang)==0 && lang==1);
    for (int id=0;id<=29;++id) {
        char text[4]; snprintf(text,sizeof(text),"%d",id);
        set_language(text);
        assert(get_param(1,&lang)==0 && lang==id);
    }
    const char *invalid_languages[]={"", "garbage", "-1", "30", "8oops", "8 ", " 8", "+8", "999999999999999999999999"};
    for (size_t i=0;i<sizeof(invalid_languages)/sizeof(invalid_languages[0]);++i) {
        set_language(invalid_languages[i]);
        assert(get_param(1,&lang)==0 && lang==1);
    }
    set_language(NULL);

    /* The export wrappers retain progress state, errors and explicit close behavior. */
    assert(trace_save_open(NULL)==DIALOG_ARG_NULL);
    assert(trace_save_init()==0);
    param[52]=5;
    assert(trace_save_open(param)==0);
    for (int i=0;i<10000;++i) assert(trace_save_status()==DIALOG_RUNNING);
    assert(trace_save_result(result)==DIALOG_NOT_FINISHED);
    assert(trace_save_progress(1,50)==DIALOG_PARAM_INVALID);
    assert(trace_save_progress(0,100)==0 && trace_save_status()==DIALOG_RUNNING);
    assert(trace_save_close()==0 && trace_save_status()==DIALOG_FINISHED);
    assert(trace_save_result(result)==0 && trace_save_term()==0);
    memset(param,0,sizeof(param)); memset(result,0,sizeof(result));

    /* Optional USB keyboard failure is explicit; no callback or device is fabricated. */
    ImeKeyboardParam keyboard={.handler=keyboard_event};
    assert(sizeof(keyboard)==32 && offsetof(ImeKeyboardParam,handler)==16);
    assert((uint32_t)ime_keyboard_open(USER_ID,NULL)==0x80BC0031);
    keyboard.handler=NULL;
    assert((uint32_t)ime_keyboard_open(USER_ID,&keyboard)==0x80BC0022);
    keyboard.handler=keyboard_event;
    assert((uint32_t)ime_keyboard_open(-1,&keyboard)==0x80BC0010);
    keyboard.option=64;
    assert((uint32_t)ime_keyboard_open(USER_ID,&keyboard)==0x80BC0015);
    keyboard.option=63; keyboard.reserved1[3]=1;
    assert((uint32_t)ime_keyboard_open(USER_ID,&keyboard)==0x80BC0032);
    keyboard.reserved1[3]=0; keyboard.reserved2[7]=1;
    assert((uint32_t)ime_keyboard_open(USER_ID,&keyboard)==0x80BC0032);
    keyboard.reserved2[7]=0;
    assert((uint32_t)ime_keyboard_open(USER_ID,&keyboard)==0x80BC0004);
    keyboard.option=0;
    assert((uint32_t)ime_keyboard_open(USER_ID,&keyboard)==0x80BC0004);

    /* MsgDialog: a user message finishes with OK; a progress bar runs until closed. */
    assert(msg_init()==0);
    memset(param+56,0,4); param[56]=1;
    assert(msg_open(param)==0 && msg_status()==DIALOG_FINISHED);
    assert(msg_result(result)==0);
    memcpy(&value,result+4,4); assert(value==1);
    param[56]=2;
    assert(msg_open(param)==0 && msg_status()==DIALOG_RUNNING);
    assert(msg_result(result)==DIALOG_NOT_FINISHED);
    assert(msg_progress(0,50)==0 && msg_progress(1,50)==DIALOG_PARAM_INVALID);
    assert(msg_close()==0 && msg_status()==DIALOG_FINISHED && msg_close()==DIALOG_NOT_RUNNING);
    assert(msg_progress(0,100)==DIALOG_NOT_RUNNING);
    assert(msg_result(NULL)==DIALOG_ARG_NULL);
    assert(msg_term()==0 && msg_open(NULL)==DIALOG_ARG_NULL);

    /* SaveDataDialog: mode at offset 52 (5 = progress bar); result after the mode field. */
    assert(save_init()==0 && save_ready()==1);
    param[52]=5;
    assert(save_open(param)==0 && save_status()==DIALOG_RUNNING && save_progress(0,10)==0);
    assert(save_close()==0 && save_result(result)==0);
    memcpy(&value,result+8,4); assert(value==0); /* closed by the game: no button */
    param[52]=2;
    assert(save_open(param)==0 && save_status()==DIALOG_FINISHED && save_result(result)==0);
    memcpy(&value,result+8,4); assert(value==1);
    assert(save_term()==0);

    /* Save list: the player's choice comes back as the save directory. */
    char names[2][32]={"SAVE0001","SAVE0002"}, chosen[32];
    unsigned char items[64]={0}, list[128]={0}, out[64]={0};
    const char *names_ptr=names[0]; uint32_t name_count=2; const char *new_title="New";
    memcpy(items+16,&names_ptr,8); memcpy(items+24,&name_count,4); memcpy(items+32,&new_title,8);
    unsigned char *items_ptr=items; char *chosen_ptr=chosen;
    list[52]=1; list[56]=2; memcpy(list+72,&items_ptr,8);
    memcpy(out+16,&chosen_ptr,8);
    assert(save_init()==0 && save_open(list)==0 && save_status()==DIALOG_RUNNING);
    choice_next=2; /* entries: New save, SAVE0001, SAVE0002 */
    assert(save_status()==DIALOG_FINISHED && save_result(out)==0 && !strcmp(chosen,"SAVE0002"));
    memcpy(&value,out+4,4); assert(value==0);
    memcpy(&value,out+8,4); assert(value==1);
    assert(save_open(list)==0);
    choice_next=0;
    assert(save_status()==DIALOG_FINISHED && save_result(out)==0 && chosen[0]==0); /* new save */
    assert(save_open(list)==0);
    choice_next=-2;
    assert(save_status()==DIALOG_FINISHED && save_result(out)==0);
    memcpy(&value,out+4,4); assert(value==SAVE_RESULT_CANCELED);
    assert(save_term()==0);

    /* PlayGo: comprehensive metadata, completeness, fallback, boundary, batch and lifecycle contracts. */
    {
        static const unsigned char dummy[4]={1,2,3,4};
        /* Valid 20-byte PlayGo headers ("plgo", u16 chunk_cnt @10, u32 file_size @16). */
        static const unsigned char plgo_100[20]={
            'p','l','g','o', 0,0,0,0, 1,0, 100,0, 2,0, 1,0, 0x60,0x15,0,0
        };
        static const unsigned char plgo_2_min12[12]={
            'p','l','g','o', 0,0,0,0, 0,0, 2,0
        };
        static const unsigned char plgo_1000[12]={
            'p','l','g','o', 0,0,0,0, 1,0, 0xe8,0x03
        };
        static const unsigned char plgo_bad_magic[12]={
            'N','O','P','E', 0,0,0,0, 1,0, 100,0
        };
        static const unsigned char plgo_trunc[11]={
            'p','l','g','o', 0,0,0,0, 1,0, 100
        };
        static const unsigned char plgo_zero[12]={
            'p','l','g','o', 0,0,0,0, 1,0, 0,0
        };
        static const unsigned char plgo_too_many[12]={
            'p','l','g','o', 0,0,0,0, 1,0, 0xe9,0x03 /* 1001 > 1000 */
        };
        static const unsigned char plgo_invalid_ffff[12]={
            'p','l','g','o', 0,0,0,0, 1,0, 0xff,0xff
        };
        static const unsigned char plgo_bad_fsize[20]={
            'p','l','g','o', 0,0,0,0, 1,0, 100,0, 2,0, 1,0, 4,0,0,0
        };
        static const unsigned char manifest_100[]=
            "<psproject fmt=\"playgo-manifest\"><volume><chunk_info chunk_count=\"100\" scenario_count=\"1\"/></volume></psproject>";
        static const unsigned char manifest_bad_zero[]=
            "<chunk_info chunk_count=\"0\" scenario_count=\"1\"/>";
        static const unsigned char manifest_bad_garbage[]=
            "<chunk_info chunk_count=\"12x\" scenario_count=\"1\"/>";
        /* Valid archivemap.bin mirroring CUSA00785 chunk set {0, 2, 6, 9, 11, 14} -> max=14 -> 15 chunks. */
        unsigned char amap_14[4 + 6*12];
        memset(amap_14,0,sizeof(amap_14));
        amap_14[0]=6; /* count = 6 */
        const uint32_t sample_cids[6]={0,2,6,9,11,14};
        for (uint32_t i=0;i<6;++i) {
            amap_14[4+i*12]=(unsigned char)(i+1);
            amap_14[4+i*12+8]=(unsigned char)sample_cids[i];
        }
        /* Single-chunk archivemap.bin {0} -> 1 chunk. */
        unsigned char amap_0[4 + 12];
        memset(amap_0,0,sizeof(amap_0));
        amap_0[0]=1;
        /* Edition with max chunk 99 -> 100 chunks. */
        unsigned char amap_99[4 + 2*12];
        memset(amap_99,0,sizeof(amap_99));
        amap_99[0]=2;
        amap_99[4+12+8]=99;
        /* Malformed archivemap.bin variants. */
        static const unsigned char amap_zero[4]={0,0,0,0};
        unsigned char amap_trunc[4 + 10];
        memset(amap_trunc,0,sizeof(amap_trunc));
        amap_trunc[0]=1;
        unsigned char amap_trailing[4 + 12 + 1];
        memset(amap_trailing,0,sizeof(amap_trailing));
        amap_trailing[0]=1;
        unsigned char amap_bad_cid[4 + 12];
        memset(amap_bad_cid,0,sizeof(amap_bad_cid));
        amap_bad_cid[0]=1; amap_bad_cid[4+8]=0xe8; amap_bad_cid[4+9]=0x03; /* cid = 1000 */

        int32_t handle=0, speed=-1;
        uint64_t progress[2]={7,7}, eta=7;
        uint32_t out_n=0;
        uint16_t ids_buf[8];
        int8_t loci[4];
        uint16_t c0=0, c1=1, c2=2, c14=14, c15=15, c42=42, c99=99, c100=100, c999=999, c1000=1000, cinv=0xffff;

        /* 1. Lifecycle before playgo_init: must return PLAYGO_NOT_INITIALIZED (0x80B20005). */
        assert(playgo_open(&handle,NULL)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_locus(1,&c0,1,loci)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_progress(1,&c0,1,progress)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_eta(1,&c0,1,&eta)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_prefetch(1,&c0,1,3)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_chunk_ids(1,NULL,0,&out_n)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_get_speed(1,&speed)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_speed(1,2)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_todo(1,&c0,1)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_close(1)==PLAYGO_NOT_INITIALIZED);
        assert(playgo_terminate()==PLAYGO_NOT_INITIALIZED);

        /* 2. Tier 1: Primary valid playgo-chunk.dat (100 chunks) + complete install + precedence over alt. */
        const MockFile fs_primary[]={
            {"/app0/sce_sys/playgo-chunk.dat", plgo_100, sizeof(plgo_100)},
            {"/app0/sce_sys/app/playgo-chunk.dat", plgo_2_min12, sizeof(plgo_2_min12)},
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_primary,sizeof(fs_primary)/sizeof(fs_primary[0]));
        assert(playgo_init(NULL)==0);
        assert(playgo_open(NULL,NULL)==PLAYGO_BAD_POINTER);
        assert(playgo_open(&handle,NULL)==0 && handle==1);
        /* Double init and double open must fail cleanly without disrupting the active handle. */
        assert(playgo_init(NULL)==PLAYGO_ALREADY_INITIALIZED);
        int32_t handle2=99;
        assert(playgo_open(&handle2,NULL)==PLAYGO_ALREADY_STARTED && handle2==99);
        assert(playgo_get_speed(handle,&speed)==0 && speed==2);
        assert(playgo_get_speed(handle,NULL)==PLAYGO_BAD_POINTER);
        assert(playgo_speed(handle,2)==0 && playgo_speed(handle+1,2)==PLAYGO_BAD_HANDLE);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==100);
        assert(playgo_chunk_ids(handle,ids_buf,3,&out_n)==0 && out_n==3 && ids_buf[0]==0 && ids_buf[1]==1 && ids_buf[2]==2);
        assert(playgo_chunk_ids(handle,ids_buf,0,&out_n)==PLAYGO_BAD_SIZE);
        assert(playgo_chunk_ids(handle,NULL,0,NULL)==PLAYGO_BAD_POINTER);
        const uint16_t valid_batch[4]={0,1,42,99};
        memset(loci,-1,sizeof(loci));
        assert(playgo_locus(handle,valid_batch,4,loci)==0 && loci[0]==3 && loci[1]==3 && loci[2]==3 && loci[3]==3);
        assert(playgo_progress(handle,valid_batch,4,progress)==0 && progress[0]==1 && progress[1]==1);
        eta=99; assert(playgo_eta(handle,valid_batch,4,&eta)==0 && eta==0);
        assert(playgo_prefetch(handle,valid_batch,4,3)==0);
        /* Out-of-range & invalid sentinel rejected across all 4 APIs. */
        assert(playgo_locus(handle,&c100,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_progress(handle,&c100,1,progress)==PLAYGO_BAD_CHUNK);
        assert(playgo_eta(handle,&c100,1,&eta)==PLAYGO_BAD_CHUNK);
        assert(playgo_prefetch(handle,&c100,1,3)==PLAYGO_BAD_CHUNK);
        assert(playgo_locus(handle,&cinv,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_progress(handle,&cinv,1,progress)==PLAYGO_BAD_CHUNK);
        assert(playgo_eta(handle,&cinv,1,&eta)==PLAYGO_BAD_CHUNK);
        assert(playgo_prefetch(handle,&cinv,1,3)==PLAYGO_BAD_CHUNK);
        /* Batch atomicity: mixed valid+invalid leaves output buffers untouched. */
        const uint16_t mixed_batch[2]={0,100};
        loci[0]=9; loci[1]=9;
        assert(playgo_locus(handle,mixed_batch,2,loci)==PLAYGO_BAD_CHUNK && loci[0]==9 && loci[1]==9);
        progress[0]=7; progress[1]=8;
        assert(playgo_progress(handle,mixed_batch,2,progress)==PLAYGO_BAD_CHUNK && progress[0]==7 && progress[1]==8);
        eta=55;
        assert(playgo_eta(handle,mixed_batch,2,&eta)==PLAYGO_BAD_CHUNK && eta==55);
        /* Null/size/handle errors. */
        assert(playgo_locus(handle,NULL,1,loci)==PLAYGO_BAD_POINTER && playgo_locus(handle,&c0,1,NULL)==PLAYGO_BAD_POINTER);
        assert(playgo_locus(handle,&c0,0,loci)==PLAYGO_BAD_SIZE && playgo_locus(handle+1,&c0,1,loci)==PLAYGO_BAD_HANDLE);
        assert(playgo_progress(handle,&c0,0,progress)==PLAYGO_BAD_SIZE && playgo_progress(handle,NULL,1,progress)==PLAYGO_BAD_POINTER);
        assert(playgo_eta(handle,&c0,0,&eta)==PLAYGO_BAD_SIZE && playgo_eta(handle,&c0,1,NULL)==PLAYGO_BAD_POINTER);
        assert(playgo_prefetch(handle,&c0,0,3)==PLAYGO_BAD_SIZE && playgo_prefetch(handle,NULL,1,3)==PLAYGO_BAD_POINTER);
        assert(playgo_todo(handle,&c0,1)==0 && playgo_todo(handle,NULL,1)==PLAYGO_BAD_POINTER && playgo_todo(handle,&c0,0)==PLAYGO_BAD_SIZE);
        assert(playgo_close(handle)==0 && playgo_close(handle)==PLAYGO_BAD_HANDLE && playgo_terminate()==0);
        assert(playgo_open(&handle,NULL)==PLAYGO_NOT_INITIALIZED);

        /* 3. Tier 2: Alternate /app0/sce_sys/app/playgo-chunk.dat (2 chunks) when primary absent. */
        const MockFile fs_alt[]={
            {"/app0/sce_sys/app/playgo-chunk.dat", plgo_2_min12, sizeof(plgo_2_min12)},
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_alt,sizeof(fs_alt)/sizeof(fs_alt[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==2);
        assert(playgo_chunk_ids(handle,ids_buf,8,&out_n)==0 && out_n==2 && ids_buf[0]==0 && ids_buf[1]==1);
        assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==3);
        assert(playgo_locus(handle,&c1,1,loci)==0 && loci[0]==3);
        assert(playgo_locus(handle,&c2,1,loci)==PLAYGO_BAD_CHUNK && playgo_locus(handle,&c42,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_eta(handle,&c2,1,&eta)==PLAYGO_BAD_CHUNK && playgo_prefetch(handle,&c2,1,3)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 4. Exact upper boundary: 1000 chunks accepted, 1000th ID rejected. */
        const MockFile fs_1000[]={
            {"/app0/sce_sys/playgo-chunk.dat", plgo_1000, sizeof(plgo_1000)},
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_1000,sizeof(fs_1000)/sizeof(fs_1000[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==1000);
        assert(playgo_locus(handle,&c999,1,loci)==0 && loci[0]==3);
        assert(playgo_locus(handle,&c1000,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 5. Tier 3: /app0/sce_sys/playgo-manifest.xml when both .dat files absent. */
        const MockFile fs_manifest[]={
            {"/app0/sce_sys/playgo-manifest.xml", manifest_100, sizeof(manifest_100)-1},
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_manifest,sizeof(fs_manifest)/sizeof(fs_manifest[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==100);
        assert(playgo_locus(handle,&c99,1,loci)==0 && loci[0]==3);
        assert(playgo_locus(handle,&c100,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 6. Tier 4: Missing all PKG metadata (PFS-only uroot) -> derived strictly from archivemap.bin! */
        const MockFile fs_uroot[]={
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_uroot,sizeof(fs_uroot)/sizeof(fs_uroot[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==15);
        /* Perceval transition: chunk 2 + chunk 1 prefetch/progress batch ({2, 1}) + chunk 14 all succeed. */
        const uint16_t perceval_batch[2]={2,1};
        assert(playgo_locus(handle,perceval_batch,2,loci)==0 && loci[0]==3 && loci[1]==3);
        assert(playgo_progress(handle,perceval_batch,2,progress)==0 && progress[0]==1 && progress[1]==1);
        assert(playgo_eta(handle,&c2,1,&eta)==0 && eta==0);
        assert(playgo_prefetch(handle,perceval_batch,2,3)==0);
        assert(playgo_locus(handle,&c14,1,loci)==0 && loci[0]==3);
        /* Must NOT blindly accept arbitrary chunks beyond archivemap.bin max! */
        assert(playgo_locus(handle,&c15,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_locus(handle,&c42,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_locus(handle,&cinv,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_eta(handle,&c15,1,&eta)==PLAYGO_BAD_CHUNK);
        assert(playgo_prefetch(handle,&c15,1,3)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* Alternate archivemap.bin max bounds: 0 -> 1 chunk, 99 -> 100 chunks. */
        const MockFile fs_uroot_0[]={
            {"/app0/archivemap.bin", amap_0, sizeof(amap_0)},
            {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_uroot_0,sizeof(fs_uroot_0)/sizeof(fs_uroot_0[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==1);
        assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==3 && playgo_locus(handle,&c1,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        const MockFile fs_uroot_99[]={
            {"/app0/archivemap.bin", amap_99, sizeof(amap_99)},
            {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_uroot_99,sizeof(fs_uroot_99)/sizeof(fs_uroot_99[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==100);
        assert(playgo_locus(handle,&c99,1,loci)==0 && loci[0]==3 && playgo_locus(handle,&c100,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 7. Malformed metadata at ANY tier FAILS CLOSED (0 chunks) even if lower tiers are valid. */
        const struct { const unsigned char *buf; size_t sz; } bad_plgos[]={
            {plgo_bad_magic, sizeof(plgo_bad_magic)},
            {plgo_trunc, sizeof(plgo_trunc)},
            {plgo_zero, sizeof(plgo_zero)},
            {plgo_too_many, sizeof(plgo_too_many)},
            {plgo_invalid_ffff, sizeof(plgo_invalid_ffff)},
            {plgo_bad_fsize, sizeof(plgo_bad_fsize)},
        };
        for (size_t i=0;i<sizeof(bad_plgos)/sizeof(bad_plgos[0]);++i) {
            const MockFile fs_bad[]={
                {"/app0/sce_sys/playgo-chunk.dat", bad_plgos[i].buf, bad_plgos[i].sz},
                {"/app0/sce_sys/app/playgo-chunk.dat", plgo_100, sizeof(plgo_100)},
                {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
                {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
                {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
                {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
                {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
            };
            mock_fs_set(fs_bad,sizeof(fs_bad)/sizeof(fs_bad[0]));
            assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
            assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0);
            assert(playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
            assert(playgo_progress(handle,&c0,1,progress)==PLAYGO_BAD_CHUNK);
            assert(playgo_eta(handle,&c0,1,&eta)==PLAYGO_BAD_CHUNK);
            assert(playgo_prefetch(handle,&c0,1,3)==PLAYGO_BAD_CHUNK);
            assert(playgo_close(handle)==0 && playgo_terminate()==0);
        }
        /* Malformed alt playgo-chunk.dat fails closed even if manifest & archivemap are valid. */
        const MockFile fs_bad_alt[]={
            {"/app0/sce_sys/app/playgo-chunk.dat", plgo_bad_magic, sizeof(plgo_bad_magic)},
            {"/app0/sce_sys/playgo-manifest.xml", manifest_100, sizeof(manifest_100)-1},
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_bad_alt,sizeof(fs_bad_alt)/sizeof(fs_bad_alt[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0 && playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* Malformed playgo-manifest.xml fails closed even if archivemap is valid. */
        const struct { const unsigned char *buf; size_t sz; } bad_manifests[]={
            {manifest_bad_zero, sizeof(manifest_bad_zero)-1},
            {manifest_bad_garbage, sizeof(manifest_bad_garbage)-1},
        };
        for (size_t i=0;i<2;++i) {
            const MockFile fs_bm[]={
                {"/app0/sce_sys/playgo-manifest.xml", bad_manifests[i].buf, bad_manifests[i].sz},
                {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
                {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
                {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
                {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
                {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
            };
            mock_fs_set(fs_bm,sizeof(fs_bm)/sizeof(fs_bm[0]));
            assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
            assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0 && playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
            assert(playgo_close(handle)==0 && playgo_terminate()==0);
        }

        /* Malformed archivemap.bin fails closed. */
        const struct { const unsigned char *buf; size_t sz; } bad_amaps[]={
            {amap_zero, sizeof(amap_zero)},
            {amap_trunc, sizeof(amap_trunc)},
            {amap_trailing, sizeof(amap_trailing)},
            {amap_bad_cid, sizeof(amap_bad_cid)},
        };
        for (size_t i=0;i<sizeof(bad_amaps)/sizeof(bad_amaps[0]);++i) {
            const MockFile fs_ba[]={
                {"/app0/archivemap.bin", bad_amaps[i].buf, bad_amaps[i].sz},
                {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
                {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
                {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
                {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
            };
            mock_fs_set(fs_ba,sizeof(fs_ba)/sizeof(fs_ba[0]));
            assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
            assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0 && playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
            assert(playgo_close(handle)==0 && playgo_terminate()==0);
        }

        /* 8. Genuinely incomplete installations: distinguish chunk bounds from installed-content status! */
        /* 8a. Empty /app0 (no metadata, no content) -> 0 chunks, PLAYGO_BAD_CHUNK. */
        mock_fs_set(NULL,0);
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0 && playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 8b. ONLY archivemap.bin + param.sfo (missing _data/eboot/prx) -> chunk bound known (15),
         *     but content NOT installed (locus=0 NotDownloaded, progress={0,1}, eta=UINT64_MAX, speed=0)! */
        const MockFile fs_only_amap_sfo[]={
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_only_amap_sfo,sizeof(fs_only_amap_sfo)/sizeof(fs_only_amap_sfo[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==15);
        assert(playgo_get_speed(handle,&speed)==0 && speed==0);
        loci[0]=9; assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==0);
        assert(playgo_locus(handle,&c2,1,loci)==0 && loci[0]==0);
        assert(playgo_locus(handle,&c15,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_progress(handle,&c2,1,progress)==0 && progress[0]==0 && progress[1]==1);
        assert(playgo_eta(handle,&c2,1,&eta)==0 && eta==UINT64_MAX);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 8c. Update-only PKG (playgo-chunk.dat + eboot + param.sfo, missing _data & archivemap) ->
         *     valid 100-chunk bound, but NOT installed (locus=0, progress={0,1}, eta=UINT64_MAX)! */
        const MockFile fs_update_only[]={
            {"/app0/sce_sys/playgo-chunk.dat", plgo_100, sizeof(plgo_100)},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_update_only,sizeof(fs_update_only)/sizeof(fs_update_only[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==100);
        assert(playgo_get_speed(handle,&speed)==0 && speed==0);
        assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==0);
        assert(playgo_locus(handle,&c99,1,loci)==0 && loci[0]==0);
        assert(playgo_locus(handle,&c100,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_progress(handle,&c0,1,progress)==0 && progress[0]==0 && progress[1]==1);
        assert(playgo_eta(handle,&c0,1,&eta)==0 && eta==UINT64_MAX);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 8d. Zero-byte core file (empty eboot.bin) -> incomplete, NOT installed! */
        const MockFile fs_empty_eboot[]={
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, 0},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_empty_eboot,sizeof(fs_empty_eboot)/sizeof(fs_empty_eboot[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==15);
        assert(playgo_get_speed(handle,&speed)==0 && speed==0);
        assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==0);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 8e. Regular file at /app0/_data (not a directory) -> rejected via O_DIRECTORY! */
        const MockFile fs_file_data[]={
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", dummy, sizeof(dummy)},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_file_data,sizeof(fs_file_data)/sizeof(fs_file_data[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==15);
        assert(playgo_get_speed(handle,&speed)==0 && speed==0);
        assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==0);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 8f. Valid playgo-chunk.dat + malformed archivemap.bin -> 100-chunk bound, NOT installed! */
        const MockFile fs_good_dat_bad_amap[]={
            {"/app0/sce_sys/playgo-chunk.dat", plgo_100, sizeof(plgo_100)},
            {"/app0/archivemap.bin", amap_trunc, sizeof(amap_trunc)},
            {"/app0/_data", NULL, 0},
            {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_good_dat_bad_amap,sizeof(fs_good_dat_bad_amap)/sizeof(fs_good_dat_bad_amap[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==100);
        assert(playgo_get_speed(handle,&speed)==0 && speed==0);
        assert(playgo_locus(handle,&c0,1,loci)==0 && loci[0]==0);
        assert(playgo_progress(handle,&c0,1,progress)==0 && progress[0]==0 && progress[1]==1);
        assert(playgo_eta(handle,&c0,1,&eta)==0 && eta==UINT64_MAX);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* 9. Review hardening: XML tag/attribute boundaries, embedded NUL, chunked reads, I/O errors, fsize<n. */
        static const unsigned char xml_bleed[]="<chunk_info scenario_count=\"1\"/><other chunk_count=\"100\"/>";
        static const unsigned char xml_unclosed[]="<chunk_info chunk_count=\"100\"";
        static const unsigned char xml_tag_collide[]="<chunk_info_fake chunk_count=\"100\"/>";
        static const unsigned char xml_attr_collide[]="<chunk_info max_chunk_count=\"100\"/>";
        static const unsigned char xml_over_1000[]="<chunk_info chunk_count=\"1001\"/>";
        static const unsigned char xml_nul[]="<chunk_info chunk_count=\"10\"/>\0garbage";
        const struct { const unsigned char *buf; size_t sz; } bad_xml_hard[]={
            {xml_bleed, sizeof(xml_bleed)-1},
            {xml_unclosed, sizeof(xml_unclosed)-1},
            {xml_tag_collide, sizeof(xml_tag_collide)-1},
            {xml_attr_collide, sizeof(xml_attr_collide)-1},
            {xml_over_1000, sizeof(xml_over_1000)-1},
            {xml_nul, sizeof(xml_nul)-1},
        };
        for (size_t i=0;i<sizeof(bad_xml_hard)/sizeof(bad_xml_hard[0]);++i) {
            const MockFile fs_xh[]={
                {"/app0/sce_sys/playgo-manifest.xml", bad_xml_hard[i].buf, bad_xml_hard[i].sz},
                {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
                {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
                {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
                {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
                {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
            };
            mock_fs_set(fs_xh,sizeof(fs_xh)/sizeof(fs_xh[0]));
            assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
            assert(playgo_chunk_ids(handle,ids_buf,8,&out_n)==0 && out_n==0);
            assert(playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
            assert(playgo_close(handle)==0 && playgo_terminate()==0);
        }

        /* Corrupt fsize=15 (< 20 bytes read) in 20-byte playgo-chunk.dat -> fail closed. */
        static const unsigned char plgo_fsize_15[20]={
            'p','l','g','o', 0,0,0,0, 1,0, 100,0, 2,0, 1,0, 15,0,0,0
        };
        const MockFile fs_f15[]={
            {"/app0/sce_sys/playgo-chunk.dat", plgo_fsize_15, sizeof(plgo_fsize_15)},
            {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
            {"/app0/_data", NULL, 0}, {"/app0/eboot.bin", dummy, sizeof(dummy)},
            {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
            {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
            {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
        };
        mock_fs_set(fs_f15,sizeof(fs_f15)/sizeof(fs_f15[0]));
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* Partial/chunked reads (3 bytes per call) on valid playgo-chunk.dat & archivemap.bin -> PASS. */
        mock_fs_set(fs_primary,sizeof(fs_primary)/sizeof(fs_primary[0]));
        mock_read_step=3;
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==100);
        assert(playgo_locus(handle,&c99,1,loci)==0 && loci[0]==3);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* Mid-read I/O error (r < 0 after 12 bytes) on playgo-chunk.dat -> must FAIL CLOSED! */
        mock_fs_set(fs_primary,sizeof(fs_primary)/sizeof(fs_primary[0]));
        mock_read_step=12;
        mock_fail_read_after=12;
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0);
        assert(playgo_locus(handle,&c0,1,loci)==PLAYGO_BAD_CHUNK);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

        /* Mid-read I/O error on playgo-manifest.xml after reading tag -> must FAIL CLOSED! */
        mock_fs_set(fs_manifest,sizeof(fs_manifest)/sizeof(fs_manifest[0]));
        mock_read_step=64;
        mock_fail_read_after=64;
        assert(playgo_init(NULL)==0 && playgo_open(&handle,NULL)==0);
        assert(playgo_chunk_ids(handle,NULL,0,&out_n)==0 && out_n==0);
        assert(playgo_close(handle)==0 && playgo_terminate()==0);

    /* 10. Concurrency: playgo_lock serializes all PlayGo entry points; 4 parallel callers with
           mixed valid/invalid batches must see exactly the serial results (no torn reads, no
           cross-call state corruption). */
        {
            mock_read_step=0;
            mock_fail_read_after=-1;
            const MockFile fs_conc[]={
                {"/app0/sce_sys/playgo-chunk.dat", plgo_100, sizeof(plgo_100)},
                {"/app0/archivemap.bin", amap_14, sizeof(amap_14)},
                {"/app0/_data", NULL, 0},
                {"/app0/eboot.bin", dummy, sizeof(dummy)},
                {"/app0/sce_sys/param.sfo", dummy, sizeof(dummy)},
                {"/app0/sce_module/libc.prx", dummy, sizeof(dummy)},
                {"/app0/sce_module/libSceFios2.prx", dummy, sizeof(dummy)},
            };
            mock_fs_set(fs_conc,sizeof(fs_conc)/sizeof(fs_conc[0]));
            int32_t conc_handle=0;
            assert(playgo_init(NULL)==0 && playgo_open(&conc_handle,NULL)==0);
            pthread_t conc_threads[4];
            void *conc_rets[4];
            for (size_t t=0;t<4;++t)
                assert(pthread_create(&conc_threads[t],NULL,playgo_conc_worker,&conc_handle)==0);
            int raced=0;
            for (size_t t=0;t<4;++t) {
                assert(pthread_join(conc_threads[t],&conc_rets[t])==0);
                raced |= conc_rets[t]!=NULL;
            }
            assert(raced==0);
            assert(playgo_close(conc_handle)==0 && playgo_terminate()==0);
            mock_fs_set(NULL,0);
        }

        mock_fs_set(NULL,0);
    }

    /* Unknown trophy handles never expose or modify local history. */
    uint32_t flags[4]={~0u,~0u,~0u,~0u}, count=7;
    assert(trophy_unlock_state(1,1,flags,&count)==TROPHY_INVALID && flags[0]==~0u && count==7);
    assert(trophy_unlock_state(1,1,NULL,&count)==TROPHY_INVALID && trophy_destroy_handle(0)==TROPHY_INVALID);

    float ratio=0; assert(safe_area(&ratio)==0 && ratio==1.0f && safe_area(NULL)==SYSTEM_PARAMETER);
    puts("services test: ok");
    return 0;
}
