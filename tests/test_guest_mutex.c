/* Guest mutex ownership, as the PS4 (FreeBSD 9 libthr) defines it: only the owner may wait on a condition or
 * unlock; anyone else gets EPERM at once and the mutex is left alone. Wwise relies on it: it checks a flag under
 * the lock, unlocks, and then calls scePthreadCondWait. */
#undef NDEBUG
#include "../src/runtime_mutex.c" /* first: it defines _GNU_SOURCE, which glibc reads at the first system header */
#include <assert.h>

#define GUEST_EPERM ((int32_t)UINT32_C(0x80020001))
#define GUEST_ETIMEDOUT ((int32_t)UINT32_C(0x8002003c))
static GuestMutex *m;
static GuestCond *c;
static int stage, freed;

static void nap(int ms) { struct timespec t = {ms / 1000, ms % 1000 * 1000000L}; nanosleep(&t, NULL); }
static int at(int *p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static void set(int *p, int v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }
static int reached(int *p, int v) { for (int i = 0; i < 2000 && at(p) < v; ++i) nap(1); return at(p) >= v; }
static void make(int type) {
    GuestAttr *a;
    assert(!attr_init(&a) && !attr_type(&a, type) && !mutex_init(&m, &a, "m") && !attr_destroy(&a) && !cond_init(&c, NULL, "c"));
    set(&stage, 0); set(&freed, 0);
}
static void drop(void) { assert(!cond_destroy(&c) && !mutex_destroy(&m)); }

static void *take_and_free(void *p) { (void)p; assert(!mutex_lock(&m)); assert(!mutex_unlock(&m)); set(&freed, 1); return NULL; }
static void others_can_lock(void) {
    pthread_t t; set(&freed, 0);
    assert(!pthread_create(&t, NULL, take_and_free, NULL));
    assert(reached(&freed, 1)); assert(!pthread_join(t, NULL));
}

/* Every wait entry point, every mutex type, without owning the mutex. */
static void refused_waits(void) {
    for (int type = 1; type <= 4; ++type) {
        make(type);
        GuestTimespec soon = {time(NULL) + 1, 0};
        assert(cond_wait(&c, &m) == GUEST_EPERM);
        assert(cond_timedwait(&c, &m, 1000) == GUEST_EPERM);
        assert(cond_abs_timedwait(&c, &m, &soon) == GUEST_EPERM);
        assert(posix_cond_wait(&c, &m) == 1 && posix_cond_timedwait(&c, &m, &soon) == 1);
        assert(!m->users && !m->owner && !m->depth);
        others_can_lock();
        drop();
    }
}

static void *hold(void *p) {
    (void)p; assert(!mutex_lock(&m)); set(&stage, 1);
    assert(reached(&stage, 2)); assert(!mutex_unlock(&m)); set(&freed, 1); return NULL;
}
/* Refused while another thread holds the mutex: at once, and that thread can still unlock. */
static void refused_while_held(void) {
    for (int type = 1; type <= 4; ++type) {
        make(type); pthread_t t; assert(!pthread_create(&t, NULL, hold, NULL)); assert(reached(&stage, 1));
        assert(cond_wait(&c, &m) == GUEST_EPERM);
        assert(!at(&freed));
        assert(mutex_unlock(&m) == GUEST_EPERM); /* nor may it release someone else's lock */
        assert(mutex_trylock(&m) != 0);
        assert(mutex_timedlock(&m, 1000) == GUEST_ETIMEDOUT); /* a lock not obtained changes nothing */
        assert(m->owner && m->owner != self() && m->depth == 1 && m->users == 1);
        GuestMutex *busy = m; assert(mutex_destroy(&m) == (int32_t)UINT32_C(0x80020010) && m == busy);
        set(&stage, 2); assert(!pthread_join(t, NULL));
        others_can_lock(); drop();
    }
}

/* The freeze: wait (refused), then the same thread's next lock/unlock while another thread is queued for the mutex. */
static void freeze_sequence(void) {
    make(1); pthread_t t;
    for (int i = 0; i < 2; ++i) {
        assert(cond_wait(&c, &m) == GUEST_EPERM);
        set(&freed, 0); assert(!pthread_create(&t, NULL, take_and_free, NULL)); nap(20);
        assert(!mutex_lock(&m)); assert(!mutex_unlock(&m));
        assert(reached(&freed, 1)); assert(!pthread_join(t, NULL));
    }
    drop();
}

static void *waiter(void *p) {
    assert(!mutex_lock(&m)); set(&stage, 1);
    while (at(&stage) < 2) assert(!(p ? cond_timedwait(&c, &m, 30000000) : cond_wait(&c, &m)));
    assert(m->owner == self() && m->depth == 1);
    int32_t e; do e = cond_timedwait(&c, &m, 1000); while (!e); /* spurious wake-ups are legal */
    assert(e == GUEST_ETIMEDOUT); /* still the owner after a wake-up and a timeout */
    assert(m->owner == self() && m->depth == 1);
    assert(!mutex_unlock(&m)); assert(mutex_unlock(&m) == GUEST_EPERM);
    return NULL;
}
/* Legal waits release the mutex, wake up, and own it again. */
static void legal_waits(void) {
    for (int type = 1; type <= 4; ++type) for (int timed = 0; timed < 2; ++timed) {
        make(type); pthread_t t; assert(!pthread_create(&t, NULL, waiter, timed ? &m : NULL)); assert(reached(&stage, 1));
        assert(!mutex_lock(&m) && !mutex_unlock(&m)); /* so the waiter sleeps, and its mutex must stay */
        assert(mutex_destroy(&m) == (int32_t)UINT32_C(0x80020010));
        assert(!mutex_lock(&m)); set(&stage, 2); assert(!cond_broadcast(&c)); assert(!mutex_unlock(&m));
        assert(!pthread_join(t, NULL)); others_can_lock(); drop();
    }
}

static void recursion(void) {
    make(2);
    assert(!mutex_lock(&m) && !mutex_trylock(&m) && !mutex_timedlock(&m, 1000) && m->depth == 3);
    for (int i = 0; i < 3; ++i) { assert(m->owner == self()); assert(!mutex_unlock(&m)); }
    assert(!m->owner && !m->users && mutex_unlock(&m) == GUEST_EPERM);
    others_can_lock(); drop();
}

static int counter;
static void *hammer(void *p) {
    (void)p;
    for (int i = 0; i < 20000; ++i) {
        if (i % 7 == 0) assert(cond_wait(&c, &m) == GUEST_EPERM);
        if (i % 5 == 0) assert(!cond_broadcast(&c));
        assert(!mutex_lock(&m)); ++counter; assert(!mutex_unlock(&m));
    }
    return NULL;
}
static void stress(void) {
    make(1); pthread_t t[4]; counter = 0;
    for (int i = 0; i < 4; ++i) assert(!pthread_create(&t[i], NULL, hammer, NULL));
    for (int i = 0; i < 4; ++i) assert(!pthread_join(t[i], NULL));
    assert(counter == 80000 && !m->users && !m->owner); drop();
}

static void *watchdog(void *p) { (void)p; nap(60000); fputs("guest mutex test: deadlock\n", stderr); _Exit(3); }
int main(void) {
    pthread_t w; assert(!pthread_create(&w, NULL, watchdog, NULL));
    refused_waits(); refused_while_held(); freeze_sequence(); legal_waits(); recursion(); stress();
    puts("Guest mutex: ownership rules hold"); return 0;
}
