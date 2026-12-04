#define _GNU_SOURCE
#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <time.h>
typedef struct {
    unsigned returns;
    int error;
} WaitState;
static _Thread_local WaitState *current_wait;
static pthread_cond_t progress=PTHREAD_COND_INITIALIZER;
static pthread_cond_t resume=PTHREAD_COND_INITIALIZER;
static int pause_returns;
static unsigned paused_returns;
static int coordinated_wait(pthread_cond_t *event,pthread_mutex_t *mutex);
static int coordinated_timedwait(pthread_cond_t *event,pthread_mutex_t *mutex,const struct timespec *end);
#define pthread_cond_wait coordinated_wait
#define pthread_cond_timedwait coordinated_timedwait
#include "../src/runtime_event_flag.c"
#undef pthread_cond_wait
#undef pthread_cond_timedwait
/* Use real host waits, but optionally hold their return at a second condition
 * variable. This releases the runtime mutex so another API operation can win
 * before the signaled/timed-out waiter executes any runtime code. */
static int after_wait(int error,pthread_cond_t *event,pthread_mutex_t *mutex) {
    FlagWaiter *waiter=(FlagWaiter *)((char *)event - offsetof(FlagWaiter,event));
    if (!current_wait || (!error && !waiter->done)) return error;
    ++current_wait->returns; current_wait->error=error;
    if (pause_returns) {
        ++paused_returns;
        assert(pthread_cond_broadcast(&progress)==0);
        while (pause_returns) assert(pthread_cond_wait(&resume,mutex)==0);
        --paused_returns;
    }
    return error;
}
static int coordinated_wait(pthread_cond_t *event,pthread_mutex_t *mutex) {
    assert(pthread_cond_broadcast(&progress)==0);
    return after_wait(pthread_cond_wait(event,mutex),event,mutex);
}
static int coordinated_timedwait(pthread_cond_t *event,pthread_mutex_t *mutex,const struct timespec *end) {
    assert(pthread_cond_broadcast(&progress)==0);
    return after_wait(pthread_cond_timedwait(event,mutex,end),event,mutex);
}
static _Thread_local int test_priority=700;
int runtime_thread_priority(void) { return test_priority; }
typedef int32_t (ABI *Create)(uintptr_t *,const char *,uint32_t,uint64_t,const void *);
typedef int32_t (ABI *Pattern)(uintptr_t,uint64_t);
typedef int32_t (ABI *Wait)(uintptr_t,uint64_t,uint32_t,uint64_t *,uint32_t *);
typedef int32_t (ABI *Poll)(uintptr_t,uint64_t,uint32_t,uint64_t *);
typedef int32_t (ABI *Delete)(uintptr_t);
typedef int32_t (ABI *Cancel)(uintptr_t,uint64_t,int32_t *);
#define GET(type,nid) ((type)runtime_event_flag_resolve(nid))
static Create create;
static Pattern set,clear;
static Wait wait_flag;
static Poll poll_flag;
static Delete delete_flag;
static Cancel cancel_flag;
static void setup(void) {
    create=GET(Create,"BpFoboUJoZU#libkernel"); delete_flag=GET(Delete,"8mql9OcQnd4#libkernel");
    set=GET(Pattern,"IOnSvHzqu6A#libkernel"); clear=GET(Pattern,"7uhBFWRAS60#libkernel");
    wait_flag=GET(Wait,"JTvBflhYazQ#libkernel"); poll_flag=GET(Poll,"9lvj5DjHZiA#libkernel");
    cancel_flag=GET(Cancel,"PZku4ZrXJqg#libkernel");
    assert(create && delete_flag && set && clear && wait_flag && poll_flag && cancel_flag);
    assert(!runtime_event_flag_resolve("BpFoboUJoZU#libc"));
}
static void lifecycle(void) {
    struct { uintptr_t id; uint64_t canary; } handle={0,UINT64_C(0xabcdef0123456789)};
    const uint64_t high=UINT64_C(1)<<63,initial=high|5;
    assert((uint32_t)create(NULL,"test",0,0,NULL)==0x80020016);
    assert((uint32_t)create(&handle.id,NULL,0,0,NULL)==0x80020016);
    assert((uint32_t)create(&handle.id,"test",3,0,NULL)==0x80020016);
    assert((uint32_t)create(&handle.id,"test",0x30,0,NULL)==0x80020016);
    assert((uint32_t)create(&handle.id,"test",0x40,0,NULL)==0x80020016);
    assert((uint32_t)create(&handle.id,"test",0,0,&handle)==0x80020016);
    assert((uint32_t)create(&handle.id,"01234567890123456789012345678901",0,0,NULL)==0x8002003f);
    assert(create(&handle.id,"test",0x20,initial,NULL)==0 && handle.canary==UINT64_C(0xabcdef0123456789));
    uint64_t observed=0;
    assert(poll_flag(handle.id,5,1,&observed)==0 && observed==initial);
    assert(poll_flag(handle.id,6,2,&observed)==0 && observed==initial);
    assert((uint32_t)poll_flag(handle.id,6,1,&observed)==0x80020010 && observed==initial);
    assert(poll_flag(handle.id,5,0x21,&observed)==0 && observed==initial);
    assert(poll_flag(handle.id,high,1,&observed)==0 && observed==high);
    assert(set(handle.id,7)==0 && clear(handle.id,5)==0);
    assert(poll_flag(handle.id,5,0x11,&observed)==0 && observed==5);
    assert((uint32_t)poll_flag(handle.id,1,1,&observed)==0x80020010 && observed==0);
    uint32_t modes[]={0,3,0x31,0x41};
    for (size_t i=0;i<sizeof(modes)/sizeof(*modes);++i)
        assert((uint32_t)poll_flag(handle.id,1,modes[i],NULL)==0x80020016);
    assert((uint32_t)poll_flag(handle.id,0,1,NULL)==0x80020016);
    uint32_t timeout=0;
    assert((uint32_t)wait_flag(handle.id,1,1,&observed,&timeout)==0x8002003c && observed==0 && !timeout);
    timeout=1000;
    assert((uint32_t)wait_flag(handle.id,1,1,&observed,&timeout)==0x8002003c && !timeout);
    assert(set(handle.id,1)==0); timeout=1000000;
    assert(wait_flag(handle.id,1,1,NULL,&timeout)==0 && timeout==1000000);
    uintptr_t old=handle.id;
    assert(delete_flag(old)==0 && (uint32_t)delete_flag(old)==0x80020003);
    assert((uint32_t)set(old,1)==0x80020003 && (uint32_t)clear(old,0)==0x80020003);
    assert(create(&handle.id,"new",0,0,NULL)==0 && handle.id!=old);
    assert((uint32_t)poll_flag(old,1,1,NULL)==0x80020003 && delete_flag(handle.id)==0);
}
typedef struct {
    uintptr_t id;
    uint64_t bits,observed;
    uint32_t mode,timeout;
    int priority,infinite;
    int32_t result;
    WaitState state;
} Task;
static void *worker(void *context) {
    Task *task=context; test_priority=task->priority; current_wait=&task->state;
    task->result=wait_flag(task->id,task->bits,task->mode,&task->observed,task->infinite ? NULL : &task->timeout);
    return NULL;
}
static Task task(uintptr_t id,uint64_t bits,uint32_t mode,int priority) {
    return (Task){.id=id,.bits=bits,.mode=mode,.priority=priority,.timeout=5000000,.result=99};
}
static struct timespec coordination_deadline(void) {
    struct timespec end;
    assert(clock_gettime(CLOCK_REALTIME,&end)==0);
    end.tv_sec+=5;
    return end;
}
static void enrolled(uintptr_t id,unsigned count) {
    struct timespec end=coordination_deadline();
    assert(pthread_mutex_lock(&lock)==0);
    for (;;) {
        EventFlag *flag=find(id); unsigned actual=0;
        assert(flag);
        for (FlagWaiter *w=flag->first;w;w=w->next) ++actual;
        if (actual==count) break;
        assert(pthread_cond_timedwait(&progress,&lock,&end)==0);
    }
    assert(pthread_mutex_unlock(&lock)==0);
}
static void pause_waiters(int pause) {
    assert(pthread_mutex_lock(&lock)==0);
    pause_returns=pause;
    if (!pause) assert(pthread_cond_broadcast(&resume)==0);
    assert(pthread_mutex_unlock(&lock)==0);
}
static void paused(unsigned count) {
    struct timespec end=coordination_deadline();
    assert(pthread_mutex_lock(&lock)==0);
    while (paused_returns!=count)
        assert(pthread_cond_timedwait(&progress,&lock,&end)==0);
    assert(pthread_mutex_unlock(&lock)==0);
}
static void ordering(uint32_t attr,int first_priority,int second_priority,int first_wins) {
    uintptr_t id; assert(create(&id,"ordered",attr,0,NULL)==0);
    Task a=task(id,1,0x21,first_priority),b=task(id,1,0x21,second_priority);
    a.infinite=b.infinite=1;
    pthread_t first,second;
    pause_waiters(1);
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    assert(set(id,1)==0); paused(1);
    assert(pthread_mutex_lock(&lock)==0);
    assert(a.state.returns==(unsigned)first_wins);
    assert(b.state.returns==(unsigned)!first_wins);
    assert(pthread_mutex_unlock(&lock)==0);
    assert(runtime_event_flag_waiters(id)==1);
    assert(set(id,1)==0); paused(2);
    pause_waiters(0);
    assert(pthread_join(first,NULL)==0 && pthread_join(second,NULL)==0);
    assert(a.result==0 && b.result==0 && a.observed==1 && b.observed==1);
    assert(delete_flag(id)==0);
}
static void single_waiter(void) {
    uintptr_t id; assert(create(&id,"single",0x11,0,NULL)==0);
    Task a=task(id,1,1,700); a.infinite=1;
    pthread_t first; assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    uint32_t timeout=0;
    assert((uint32_t)wait_flag(id,1,1,NULL,&timeout)==0x80020001);
    assert((uint32_t)poll_flag(id,1,1,NULL)==0x80020001);
    int32_t count=0;
    assert(cancel_flag(id,8,&count)==0 && count==1);
    assert(pthread_join(first,NULL)==0 && (uint32_t)a.result==0x80020055 && a.observed==8);
    assert(poll_flag(id,8,1,NULL)==0 && delete_flag(id)==0);
}
static void cancellation_and_delete(void) {
    uintptr_t id; assert(create(&id,"multi",0x21,0,NULL)==0);
    Task a=task(id,1,1,700),b=task(id,2,1,700); pthread_t first,second;
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    int32_t count=-1;
    assert(cancel_flag(id,8,&count)==0 && count==2);
    assert(pthread_join(first,NULL)==0 && pthread_join(second,NULL)==0);
    assert((uint32_t)a.result==0x80020055 && (uint32_t)b.result==0x80020055);
    assert(a.observed==8 && b.observed==8 && !a.timeout && !b.timeout);
    a=task(id,1,1,700); b=task(id,2,1,700);
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    assert(delete_flag(id)==0);
    assert(pthread_join(first,NULL)==0 && pthread_join(second,NULL)==0);
    assert((uint32_t)a.result==0x8002000d && (uint32_t)b.result==0x8002000d);
    assert(!a.timeout && !b.timeout && (uint32_t)poll_flag(id,1,1,NULL)==0x80020003);
}
static void conditions(void) {
    uintptr_t id; assert(create(&id,"conditions",0x21,0,NULL)==0);
    Task a=task(id,3,0x21,700),b=task(id,1,2,700); pthread_t first,second;
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    assert(set(id,1)==0 && pthread_join(second,NULL)==0 && b.result==0 && b.observed==1);
    assert(runtime_event_flag_waiters(id)==1 && set(id,2)==0);
    assert(pthread_join(first,NULL)==0 && a.result==0 && a.observed==3);
    a=task(id,1,1,700); b=task(id,1,1,700);
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    assert(set(id,1)==0 && pthread_join(first,NULL)==0 && pthread_join(second,NULL)==0);
    assert(a.result==0 && b.result==0 && a.observed==1 && b.observed==1);
    assert(delete_flag(id)==0);
}
static void immediate_masks(void) {
    const uint64_t high=UINT64_C(1)<<63,initial=high|7;
    const uint32_t modes[]={1,2,0x11,0x12,0x21,0x22};
    for (size_t i=0;i<sizeof(modes)/sizeof(*modes);++i) {
        uintptr_t id; assert(create(&id,"immediate",0x21,initial,NULL)==0);
        uint32_t mode=modes[i],timeout=0;
        uint64_t bits=(mode&3)==1 ? 3 : 10,observed=0;
        assert(wait_flag(id,bits,mode,&observed,&timeout)==0 && observed==initial);
        uint64_t remaining=(mode&0x10) ? 0 : (mode&0x20) ? initial&~bits : initial;
        assert(poll_flag(id,UINT64_MAX,2,&observed)==(remaining ? 0 : ERR(16)));
        assert(observed==remaining && delete_flag(id)==0);
    }
}
static void repeated_set(uint32_t mode) {
    uintptr_t id; assert(create(&id,"repeated",0x21,0,NULL)==0);
    Task a=task(id,1,mode,700); a.infinite=1;
    pthread_t thread;
    pause_waiters(1);
    assert(pthread_create(&thread,NULL,worker,&a)==0); enrolled(id,1);
    assert(set(id,1)==0); paused(1);
    assert(runtime_event_flag_waiters(id)==0);
    /* The first successful waiter has not resumed runtime code. A second Set
     * must retain its bits rather than being consumed by that same waiter. */
    assert(set(id,1)==0);
    uint64_t observed=0;
    assert(poll_flag(id,1,1,&observed)==0 && observed==1);
    pause_waiters(0);
    assert(pthread_join(thread,NULL)==0 && a.result==0 && a.observed==1);
    assert(delete_flag(id)==0);
}
static void eligible_consumers(void) {
    uintptr_t id; assert(create(&id,"consumers",0x21,0,NULL)==0);
    Task a=task(id,1,0x21,700),b=task(id,2,0x21,700),c=task(id,1,0x21,700);
    a.infinite=b.infinite=c.infinite=1;
    pthread_t first,second,third;
    pause_waiters(1);
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    assert(pthread_create(&third,NULL,worker,&c)==0); enrolled(id,3);
    assert(set(id,3)==0); paused(2);
    assert(pthread_mutex_lock(&lock)==0);
    assert(a.state.returns==1 && b.state.returns==1 && c.state.returns==0);
    assert(pthread_mutex_unlock(&lock)==0);
    assert(runtime_event_flag_waiters(id)==1 && set(id,1)==0); paused(3);
    pause_waiters(0);
    assert(pthread_join(first,NULL)==0 && pthread_join(second,NULL)==0 && pthread_join(third,NULL)==0);
    assert(a.result==0 && b.result==0 && c.result==0);
    assert(a.observed==3 && b.observed==2 && c.observed==1);
    assert(delete_flag(id)==0);
}
/* A genuine timed wait expires, then is parked before wait_bits can commit
 * ETIMEDOUT. Set/cancel/delete must each win against that pending timeout. */
static void timeout_race(int operation,int operation_wins) {
    uintptr_t id; assert(create(&id,"timeout-race",0x21,0,NULL)==0);
    Task a=task(id,1,0x21,700); a.timeout=1000;
    pthread_t thread;
    pause_waiters(1);
    assert(pthread_create(&thread,NULL,worker,&a)==0);
    paused(1);
    assert(pthread_mutex_lock(&lock)==0);
    assert(a.state.error==ETIMEDOUT);
    assert(pthread_mutex_unlock(&lock)==0);
    if (!operation_wins) {
        pause_waiters(0);
        assert(pthread_join(thread,NULL)==0 && a.result==ERR(60) && a.observed==0 && !a.timeout);
        assert(runtime_event_flag_waiters(id)==0);
    }
    int32_t count=-1;
    if (operation==0) assert(set(id,1)==0);
    else if (operation==1) assert(cancel_flag(id,8,&count)==0 && count==operation_wins);
    else assert(delete_flag(id)==0);
    if (operation_wins) {
        pause_waiters(0);
        assert(pthread_join(thread,NULL)==0);
        assert(a.result==(operation==0 ? 0 : operation==1 ? ERR(85) : ERR(13)));
        assert(a.observed==(operation==0 ? 1u : operation==1 ? 8u : 0u) && !a.timeout);
    }
    if (operation!=2) {
        uint64_t observed=0,expected=operation==0 && operation_wins ? 0 : operation==0 ? 1 : 8;
        assert(poll_flag(id,UINT64_MAX,2,&observed)==(expected ? 0 : ERR(16)));
        assert(observed==expected && delete_flag(id)==0);
    } else assert(poll_flag(id,1,1,NULL)==ERR(3));
}
/* A satisfied waiter has already left the queue but still owns an active
 * reference. Cancellation/deletion must not overwrite its successful result. */
static void satisfied_race(int deleting) {
    uintptr_t id; assert(create(&id,"satisfied-race",0x21,0,NULL)==0);
    Task a=task(id,1,0x21,700),b=task(id,2,1,700);
    a.infinite=b.infinite=1;
    pthread_t first,second;
    pause_waiters(1);
    assert(pthread_create(&first,NULL,worker,&a)==0); enrolled(id,1);
    assert(pthread_create(&second,NULL,worker,&b)==0); enrolled(id,2);
    assert(set(id,1)==0); paused(1);
    int32_t count=-1;
    if (deleting) assert(delete_flag(id)==0);
    else assert(cancel_flag(id,8,&count)==0 && count==1);
    paused(2);
    pause_waiters(0);
    assert(pthread_join(first,NULL)==0 && pthread_join(second,NULL)==0);
    assert(a.result==0 && a.observed==1);
    assert(b.result==(deleting ? ERR(13) : ERR(85)) && b.observed==(deleting ? 0u : 8u));
    if (!deleting) assert(delete_flag(id)==0);
}
int main(void) {
    setup(); lifecycle(); immediate_masks();
    ordering(0x21,500,700,1); ordering(0x21,700,500,1);
    ordering(0x22,500,700,1); ordering(0x22,700,500,0);
    ordering(0x22,700,700,1);
    single_waiter(); conditions(); cancellation_and_delete();
    repeated_set(0x21); repeated_set(0x11); eligible_consumers();
    for (int operation=0;operation<3;++operation) {
        timeout_race(operation,0); timeout_race(operation,1);
    }
    satisfied_race(0); satisfied_race(1);
    puts("PASS: event flag ABI, masks, stable FIFO/priority, repeated sets, consumers and timeout/cancel/delete races");
    return 0;
}
