#ifndef CCM_H
#define CCM_H

/* NOTE: only takes effect if ccm.h is included before any system header */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <poll.h>
#include <stdalign.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

// -----------------------------------------------------------------------------
// [1] Aliases
// -----------------------------------------------------------------------------
typedef int8_t   s8 ;
typedef int16_t  s16;
typedef int32_t  s32;
typedef int64_t  s64;

typedef uint8_t  u8 ;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef float f32;
typedef double f64;

typedef char c8;
typedef unsigned char uc8;

typedef size_t    uw;
typedef ssize_t   sw;
typedef ptrdiff_t lll;

typedef struct ccm_arena         ccm_arena;

typedef struct ccm_str8_buf      ccm_str8_buf;
typedef struct ccm_str8_view     ccm_str8_view;
typedef struct ccm_str8_array    ccm_str8_array;
typedef struct ccm_str8_dynarray ccm_str8_dynarray;

typedef struct ccm_target*       ccm_rbvalue_t;
typedef struct ccm_ring_buffer   ccm_ring_buffer;

typedef enum   ccm_event         ccm_event;
typedef struct pollfd            pollfd;
typedef struct ccm_pipe          ccm_pipe;
typedef struct ccm_childproc     ccm_childproc;
typedef struct ccm_proc_mgr      ccm_proc_mgr;

typedef struct ccm_target        ccm_target;
typedef struct ccm_target_array  ccm_target_array;
typedef struct ccm_target_dynarray ccm_target_dynarray;
typedef struct ccm_spec          ccm_spec;

typedef struct ccm_cache_entry   ccm_cache_entry;
typedef struct ccm_cache         ccm_cache;


// -----------------------------------------------------------------------------
// [2] Config & Helper Macros
// -----------------------------------------------------------------------------
#ifdef __GNUC__
#    define ccm_unreachable()  __builtin_unreachable()
#elif defined(_MSC_VER)
#    define ccm_unreachable()  __assume(false)
#else
#    define ccm_unreachable()
#endif
#define ccm_assert(expr)     assert(expr)
#define ccm_unused(...)      ((void)((bool[]){__VA_ARGS__}))
#define ccm_ignore(...)      ccm_unused(__VA_ARGS__)
#define ccm_countof(a)       ((lll)(sizeof((a))/sizeof((a)[0])))
#define ccm_lengthof(a)      (ccm_countof(a) - 1)
#define ccm_container_of(ptr, type, member) /* https://en.wikipedia.org/wiki/Offsetof */ \
    ((type *)((char *)(ptr) - offsetof(type, member)))
#define ccm_swap(T, x, y)                       \
    do {                                        \
        T *xx = &(x);                           \
        T *yy = &(y);                           \
        T temp = *xx;                           \
        *xx = *yy;                              \
        *yy = temp;                             \
    } while (0)

#ifndef ccm_malloc
#define ccm_malloc malloc
#endif /* backend_malloc */

#ifndef ccm_calloc
#define ccm_calloc(cap) calloc(1, cap)
#endif /* backend_malloc */

#ifndef ccm_realloc
#define ccm_realloc realloc
#endif /* backend_realloc */

#ifndef ccm_reallocarray
#define ccm_reallocarray reallocarray
#endif /* base_reallocarray */

#ifndef ccm_free
#define ccm_free free
#endif  /* ccm_free */

#ifdef __GNUC__
#    define CCM_ATTR_PRINTF(fmt, args) __attribute__ ((format (printf, fmt, args)))
#else
#    define CCM_ATTR_PRINTF(fmt, args)
#endif

#define ccm_internal static

#ifndef ccm_api
#define ccm_api static
#endif

// -----------------------------------------------------------------------------
// [3] Logger
// -----------------------------------------------------------------------------
enum {
    CCM_LOG_NONE = 0,
    CCM_LOG_INFO,
    CCM_LOG_WARN,
    CCM_LOG_DEBUG,
    CCM_LOG_ERROR,
};

void ccm_panic(c8 const *fmt, ...) CCM_ATTR_PRINTF(1, 2);
void ccm_log(s32 l, c8 const *fmt, ...) CCM_ATTR_PRINTF(2, 3);

// -----------------------------------------------------------------------------
// [4] Arena
// -----------------------------------------------------------------------------
#ifndef CCM_ARENA_DEFAULT_CAP
#define CCM_ARENA_DEFAULT_CAP (64 * 1024 * 1024) /* 64mb */
#endif /* CCM_ARENA_DEFAULT_CAP */

struct ccm_arena {
    u8 *memory;
    lll cap;
    lll off;
};

ccm_arena ccm_arena_init(lll capacity);
void *ccm_arena_allocarray(ccm_arena *arena, lll itemsize, lll itemcount, lll align);
void  ccm_arena_reset(ccm_arena *arena);
void  ccm_arena_log_stats(ccm_arena *arena);
void  ccm_arena_deinit(ccm_arena *arena);

#define ccm_lifetime(arena) ccm_as_scratch_arena(arena)
#define ccm_as_scratch_arena(arena)                             \
    for (ccm_arena _restore_arena = (arena),                    \
             *_arena_ptr = &(arena);                            \
         _arena_ptr != NULL;                                    \
         *_arena_ptr = _restore_arena, _arena_ptr = NULL)

#define ccm_arena_type_align(t,a)   (t *)ccm_arena_allocarray(a, 0, 0, alignof(t))

#define X__arena_alloc_x(_1, _2, _3, name, ...) name
#define X__arena_alloc_1(t, a    ) (t *)ccm_arena_allocarray(a, sizeof(t), 1, alignof(t))
#define X__arena_alloc_n(t, a, c ) (t *)ccm_arena_allocarray(a, sizeof(t), c, alignof(t))
#define ccm_arena_alloc(...)                                    \
    X__arena_alloc_x(__VA_ARGS__,                               \
                     X__arena_alloc_n,                          \
                     X__arena_alloc_1, /*dummy*/)(__VA_ARGS__)

#define ccm_arena_flexalloc(t, m, a, c)                                 \
    (t*)ccm_arena_allocarray(a, offsetof(t, m[c]), 1, alignof(t))

// -----------------------------------------------------------------------------
// [5] Ring Buffer
// -----------------------------------------------------------------------------
struct ccm_ring_buffer {
    s32 read;
    s32 write;
    s32 cap;
    s32 len;
    ccm_rbvalue_t *items;
};


ccm_ring_buffer ccm_init_rb(ccm_arena *arena, lll cap);
void          ccm_rb_push(ccm_ring_buffer *rb, ccm_rbvalue_t v);
ccm_rbvalue_t ccm_rb_pop(ccm_ring_buffer *rb);
ccm_rbvalue_t ccm_rb_peek(ccm_ring_buffer const *rb);

// -----------------------------------------------------------------------------
// [6] Dynamic Array
// -----------------------------------------------------------------------------
enum /* whether to memset with 0 or not */ {
    CCM_ZERO_MEM,
    CCM_NOZERO_MEM,
};

#define CCM_DA_INITIAL_CAP 16

#define ccm_da_for(i, da)        for ((i) = 0; (i) < (da)->len; ++(i))

#define X__da_foreach_it(t, da) X__da_foreach_itrname(t, it, da)
#define X__da_foreach_itrname(t, itrname, da)   \
    for (t *itrname = (da)->items;              \
         itrname != (da)->items + (da)->len;    \
         ++itrname)

#define X__da_foreach_x(_1, _2, _3, name, ...) name
#define ccm_da_foreach(...)                                             \
    X__da_foreach_x(__VA_ARGS__,                                        \
                    X__da_foreach_itrname,                              \
                    X__da_foreach_it, /* dummy */ )(__VA_ARGS__)

#define ccm_da_init(da, capacity, flag)         \
    do {                                        \
        lll cap = (capacity);                   \
        lll item_size = sizeof((da)->items[0]); \
        lll nbytes = cap * item_size;           \
        (da)->items = ccm_malloc(nbytes);       \
        (da)->cap   = cap;                      \
        (da)->len   = 0;                        \
        (da)->items = flag == CCM_ZERO_MEM ?    \
            memset((da)->items, 0, nbytes) :    \
            (da)->items;                        \
    } while(0)

/* NOTE: the locals have distinct X__ names so that ccm_da_append can pass its own
 * capacity to ccm_da_grow (a shared name would expand to `lll cap = (cap);`). */
#define ccm_da_grow(da, newcap)                                         \
    do {                                                                \
        lll X__grow_cap = (newcap);                                     \
        if ((da)->cap > X__grow_cap) break;   /* no shrink */           \
        lll X__grow_isz = sizeof((da)->items[0]);                       \
        void *X__grow_p = ccm_realloc((da)->items,                      \
                                      (X__grow_cap * X__grow_isz));     \
        if (X__grow_p == NULL) {                                        \
            ccm_panic("ccm_realloc failed at %s: %d",                   \
                      __FILE_NAME__, __LINE__);                         \
        }                                                               \
        (da)->items = X__grow_p;                                        \
        (da)->cap   = X__grow_cap;                                      \
    } while(0)


#define ccm_da_append(da, item)                                         \
    do {                                                                \
        lll X__app_cap = (da)->cap;                                     \
        lll X__app_len = (da)->len;                                     \
        if (X__app_len == X__app_cap) {                                 \
            X__app_cap = X__app_cap == 0 ? CCM_DA_INITIAL_CAP           \
                                         : X__app_cap * 2;              \
            ccm_da_grow(da, X__app_cap);                                \
        }                                                               \
        (da)->items[X__app_len] = (item);                               \
        ++(da)->len;                                                    \
    } while(0)

#define ccm_da_deinit(da)                       \
    do {                                        \
        ccm_assert((da)->items);                \
        ccm_free((da)->items);                  \
        (da)->cap = 0;                          \
        (da)->len = 0;                          \
        (da)->items = NULL;                     \
    } while (0)

// -----------------------------------------------------------------------------
// [7] Strings
// -----------------------------------------------------------------------------
struct ccm_str8_buf {
    lll cap;
    lll len;
    c8 *items;
};
struct ccm_str8_view {
    lll len;
    c8 *items;
};
struct ccm_str8_array {
    lll len;
    c8 **items;
};
struct ccm_str8_dynarray {
    lll cap;
    lll len;
    c8 const**items;
};

// -----------------------------------------------------------------------------
// [8] ChildProc
// -----------------------------------------------------------------------------
#ifndef CCM_CHILDPROC_REPORT_BUF_CAP
#define CCM_CHILDPROC_REPORT_BUF_CAP (8*1024) /* 8kb */
#endif /* CCM_CHILDPROC_REPORT_BUF_CAP */

enum ccm_event {
    CCM_EVENT_WAIT_ERROR   = 1 << 0,
    CCM_EVENT_WAIT_TERM    = 1 << 1,
    CCM_EVENT_WAIT_DONE    = 1 << 2,
    CCM_EVENT_WAIT_PENDING = 1 << 3,

    CCM_EVENT_POLLIN       = 1 << 10,
    CCM_EVENT_POLLHUP      = 1 << 11,
    CCM_EVENT_POLLERR      = 1 << 12,

};

struct ccm_pipe {
    s32 read;
    s32 write;
};
struct ccm_childproc {
    pid_t pid;
    s32 status;
    f64 start_ms;               /* wall-clock start time, from ccm_now_ms() */
    ccm_pipe pipe;              /* pipe.read is -1 once closed */

    c8 **cmd;
    ccm_str8_buf report;
    ccm_target *target;
};

struct ccm_proc_mgr {
    s32           maxjobs;
    s32           nrunning;
    s32           timeout;
    ccm_spec      *spec;
    ccm_event     *evs;
    ccm_childproc *cps;
    pollfd        *pfds;
};

ccm_proc_mgr ccm_proc_mgr_init(ccm_spec *spec, s32 timeout);
bool ccm_proc_mgr_run(ccm_proc_mgr *pm);   /* false if any job failed */
void ccm_proc_mgr_deinit(ccm_proc_mgr *pm);

bool ccm_childproc_fork(ccm_childproc *cp);
void ccm_childproc_read(ccm_childproc *cp);
void ccm_childproc_close(ccm_childproc *cp);

void ccm_childproc_report(ccm_childproc *cp);

// -----------------------------------------------------------------------------
// [9] Build Specification & Build Targets
// -----------------------------------------------------------------------------
#define ccm_str8_array_len(...) ccm_countof(((c8 *[]){__VA_ARGS__}))
#define ccm_str8_array(...)                     \
    (ccm_str8_array) {                          \
        .len = ccm_str8_array_len(__VA_ARGS__), \
            .items = (c8 *[]){ __VA_ARGS__ },   \
            }

#define X__deps_array_len(...) ccm_countof(((ccm_target *[]){__VA_ARGS__}))
#define X__deps_array(...)                              \
    (ccm_target_array) {                                \
        .len = X__deps_array_len(__VA_ARGS__),          \
            .items = (ccm_target *[]){ __VA_ARGS__ },   \
            }

#define ccm_deps_array_len(...) X__deps_array_len(__VA_ARGS__)
#define ccm_deps_array(...)     X__deps_array(__VA_ARGS__)

struct ccm_target_array {
    lll len;
    ccm_target **items;
};
struct ccm_target_dynarray {
    lll cap;
    lll len;
    ccm_target **items;
};
struct ccm_target {
    c8 *name;
    ccm_str8_array sources;
    ccm_str8_array watch;
    ccm_str8_array pre_opts;
    ccm_str8_array post_opts;

    ccm_target_array deps;
    ccm_target_array revdeps;

    /* scheduling state, owned by ccm_spec_schedule and ccm_proc_mgr_run */
    s32 level;
    s32 visited;
    s32 collected;
    s32  pending;   /* dirty deps that have not finished building in this run */
    bool dirty;     /* must be rebuilt in this run */
    bool done;      /* rebuilt successfully in this run */
    bool failed;    /* its job failed in this run */
    u64  cmdhash;   /* hash of the compile command, recorded in the ccm_cache */
};
struct ccm_spec {
    s32 j;
    c8 *compiler;
    c8 *output_flag;
    ccm_arena arena;
    ccm_str8_array common_opts;
    ccm_target_array deps;
};
void  ccm_stats(void);

bool ccm_target_needs_rebuild(ccm_target const *t);
bool ccm_target_is_dirty(ccm_cache *cache, ccm_target const *t);
c8 **ccm_compile_cmd(ccm_spec *spec, ccm_target const *t);
u64  ccm_cmd_hash(c8 *const *cmd);

s32  ccm_spec_schedule_target(ccm_spec *spec, ccm_target *t, ccm_target_dynarray *ta);
void ccm_spec_toposort(ccm_spec *spec);
void ccm_spec_schedule(ccm_spec *spec);

bool ccm_spec_build(ccm_spec *spec);   /* false if any target failed */
bool ccm_spec_clean(ccm_spec *spec);

void ccm_bootstrap(s32 argc, c8 **argv);

c8   *ccm_shift_args(s32 *argc, c8 ***argv);

void  ccm_cmd_print(ccm_arena a, c8 **cmd);

void ccm_compute_dependents(ccm_spec *spec);

// -----------------------------------------------------------------------------
// [10] Build Cache
// -----------------------------------------------------------------------------
/* For every output, the hash of the command that last built it successfully.
 * A target whose command changed (flags, sources, compiler, ...) is rebuilt even
 * if its output is newer than its inputs. Stored as "<hex hash> <name>" lines. */
#ifndef CCM_CACHE_FILE
#define CCM_CACHE_FILE ".ccm_cache"
#endif /* CCM_CACHE_FILE */

struct ccm_cache_entry {
    c8 const *name;
    u64 hash;
};
struct ccm_cache {
    lll cap;
    lll len;
    ccm_cache_entry *items;
};

void ccm_cache_load(ccm_cache *c, ccm_arena *arena, c8 const *path);
ccm_cache_entry *ccm_cache_find(ccm_cache *c, c8 const *name);
void ccm_cache_set(ccm_cache *c, c8 const *name, u64 hash);
void ccm_cache_remove(ccm_cache *c, c8 const *name);
bool ccm_cache_save(ccm_cache const *c, c8 const *path);
void ccm_cache_deinit(ccm_cache *c);


#endif /* CCM_H */

#if defined(CCM_IMPLEMENTATION) && !defined(CCM_IMPLEMENTATION_INCLUDED)
#define CCM_IMPLEMENTATION_INCLUDED
// -----------------------------------------------------------------------------
// Utils
// -----------------------------------------------------------------------------
s32 ccm_s32_max(s32 a, s32 b)
{
    return a > b ? a : b;
}

s32 ccm_s32_min(s32 a, s32 b)
{
    return a < b ? a : b;
}

/* monotonic wall-clock time; clock() would measure this process's CPU time */
f64 ccm_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (f64)ts.tv_sec * 1e3 + (f64)ts.tv_nsec / 1e6;
}

// -----------------------------------------------------------------------------
// Logger
// -----------------------------------------------------------------------------
void ccm_fputs(s32 l, c8 const *restrict s, FILE *restrict stream)
{
    ccm_ignore(l, s, stream);
    c8 const *level = NULL;
    switch(l) {
    case CCM_LOG_INFO:  level = "[INFO]";  break;
    case CCM_LOG_WARN:  level = "[WARN]";  break;
    case CCM_LOG_DEBUG: level = "[DEBUG]"; break;
    case CCM_LOG_ERROR: level = "[ERROR]"; break;
    case CCM_LOG_NONE:  level = "";         break;
    default: ccm_unreachable();
    }
    fputs(level, stream);
    fputs(s, stream);
}

void ccm_panic(c8 const *fmt, ...)
{
    fputs("[PANIC] ", stdout);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
    fputs("\n", stdout);
    abort();
}

void ccm_log(s32 l, c8 const *fmt, ...)
{
    va_list ap;
    ccm_fputs(l, " ", stdout);

    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
}

void ccm_sep(s32 len)
{
    for (;len;--len) ccm_fputs(CCM_LOG_NONE, "=", stdout);
    ccm_fputs(CCM_LOG_NONE, "\n", stdout);
}

// -----------------------------------------------------------------------------
// Arena
// -----------------------------------------------------------------------------
ccm_arena ccm_arena_init(lll capacity)
{
    ccm_arena arena = {0};
    arena.memory = ccm_malloc(capacity);
    if (arena.memory == NULL) {
        ccm_panic("ERROR :: arena_init: backend malloc: out of memory\n");
    }
    arena.cap = capacity;
    arena.off = 0;

    return arena;
}

void* ccm_arena_allocarray(ccm_arena *arena, lll itemsize, lll itemcount, lll align)
{
    assert((align & (align - 1)) == 0 && "align arg must be a power of 2");
    lll nbytes  = itemsize * itemcount;
    if (itemcount != 0 && nbytes / itemcount != itemsize) {
        ccm_panic("ERROR :: arena_alloc: size overflow\n");
    }

    lll padding = -((uintptr_t)(arena->memory + arena->off)) & (align - 1);
    if (nbytes + padding > arena->cap - arena->off) {
        ccm_panic("ERROR :: arena_alloc: out of memory\n");
    }

    arena->off += padding;
    void *p = arena->memory + arena->off;
    arena->off += nbytes;

    return p;
}

void ccm_arena_reset(ccm_arena *arena)
{
    arena->off = 0;
}

void ccm_arena_log_stats(ccm_arena *arena)
{
    ccm_log(CCM_LOG_INFO, "spec.arena total commited memory = %ld\n", arena->off);
}

void ccm_arena_deinit(ccm_arena *arena)
{
    ccm_arena_log_stats(arena);
    ccm_free(arena->memory);
    arena->cap = 0;
    arena->off = 0;
    arena->memory = NULL;
}
// -----------------------------------------------------------------------------
// Strings
// -----------------------------------------------------------------------------
c8 *ccm_fmt(ccm_arena *arena, char const *fmt, ...)
{
    va_list ap;
    lll len = 0;

    va_start(ap, fmt);
    len = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);

    if (len < 0) return NULL;

    lll mark = arena->off;
    void *p = ccm_arena_alloc(c8, arena, len + 1); /* NOTE +1 */

    va_start(ap, fmt);
    len = vsnprintf(p, len + 1, fmt, ap);
    va_end(ap);

    if (len < 0) {
        arena->off = mark;
        return NULL;
    }
    return p;
}

c8 *ccm_concat(ccm_arena *arena, c8 **str8s)
{
    if (!str8s || !*str8s) return "";

    s32 len = 0;
    s32 count = 0;
    for (c8 **s = str8s; *s; ++s, ++count) {
        len += strlen(*s);
    }
    len += count - 1;  // spaces between strings
    len += 1;          // null terminator

    c8 *buf = ccm_arena_alloc(c8, arena, len);
    c8 *p = buf;

    for (s32 i = 0; i < count; ++i) {
        s32 slen = strlen(str8s[i]);
        memcpy(p, str8s[i], slen);
        p += slen;

        if (i != count - 1) {
            *p++ = ' ';
        }
    }
    *p = '\0';
    return buf;
}

// -----------------------------------------------------------------------------
// Ring Buffer
// -----------------------------------------------------------------------------
void ccm_rb_push(ccm_ring_buffer *rb, ccm_rbvalue_t v)
{
    ccm_assert(rb->len < rb->cap);
    ++rb->len;
    rb->items[rb->write] = v;
    rb->write = (rb->write + 1) % rb->cap;
}

ccm_rbvalue_t ccm_rb_pop(ccm_ring_buffer *rb)
{
    ccm_assert(rb->len > 0);
    --rb->len;
    ccm_rbvalue_t item = rb->items[rb->read];
    rb->read = (rb->read + 1)%rb->cap;
    return item;
}

ccm_rbvalue_t ccm_rb_peek(ccm_ring_buffer const *rb)
{
    return rb->len > 0 ? rb->items[rb->read] : NULL;
}

void ccm_rb_print(ccm_ring_buffer const *rb)
{
    ccm_log(CCM_LOG_DEBUG, "rb->cap = %d, rb->len = %d, rb->read = %d, rb->write = %d\n",
            rb->cap, rb->len, rb->read, rb->write);

    for (s32 i = 0; i < rb->len; ++i) {
        ccm_log(i == 0 ? CCM_LOG_DEBUG : CCM_LOG_NONE, "rb[%d] = %s%s",
                i,
                rb->items[(rb->read + i) % rb->cap]->name,
                i == rb->len - 1 ? "\n" : ", ");
    }
}

// -----------------------------------------------------------------------------
// Stats
// -----------------------------------------------------------------------------
/* NOTE: must come before the first fork()/stat() call it is meant to count */
#ifdef CCM_STATS
static s32 fork_count = 0;
static s32 stat_count = 0;

#define fork()          (++fork_count, fork())
#define stat(path, buf) (++stat_count,                                  \
                         ccm_log(CCM_LOG_INFO, "%s: %d, stat(%s)\n",    \
                                 __FILE_NAME__, __LINE__, path),        \
                         stat(path, buf))

void ccm_stats(void)
{
    ccm_log(CCM_LOG_DEBUG, "CCM_STATS: fork_count = %d\n", fork_count);
    ccm_log(CCM_LOG_DEBUG, "CCM_STATS: stat_count = %d\n", stat_count);
}
#endif /* CCM_STATS */

// -----------------------------------------------------------------------------
// ChildProc
// -----------------------------------------------------------------------------
bool ccm_childproc_fork(ccm_childproc *cp)
{
    c8 *pathname = cp->cmd[0];
    c8 **argv    = cp->cmd;
    pid_t cpid   = fork();

    switch (cpid) {
    case -1: {
        ccm_log(CCM_LOG_ERROR, "target [%s]: fork failed, %s\n",
                cp->target->name,
                strerror(errno));
        return false;
    }
    case 0: {
        close(cp->pipe.read);
        dup2(cp->pipe.write, STDOUT_FILENO);
        dup2(cp->pipe.write, STDERR_FILENO);
        close(cp->pipe.write);

        execvp(pathname, (c8 *const*)argv);
        /* NOTE: stderr is the pipe now, so this ends up in the target's report.
         * _exit, not exit: exit would flush stdio buffers copied from the parent. */
        dprintf(STDERR_FILENO, "[ERROR] execvp %s failed: %s\n",
                pathname, strerror(errno));
        _exit(127);
    }
    default: {
        close(cp->pipe.write);
        cp->pid = cpid;
        cp->start_ms = ccm_now_ms();
    }
    }
    return true;
}

/* reads everything currently available, until EOF or EAGAIN */
void ccm_childproc_read(ccm_childproc *cp)
{
    if (cp->pipe.read < 0) return;

    for (;;) {
        if (cp->report.len == cp->report.cap) {
            ccm_da_grow(&cp->report, cp->report.cap * 2);
        }
        sw n = read(cp->pipe.read,
                    cp->report.items + cp->report.len,
                    cp->report.cap - cp->report.len);
        if (n > 0) {
            cp->report.len += n;
            continue;
        }
        if (n == 0) break;                      /* EOF */
        if (errno == EINTR) continue;
        if (errno != EAGAIN) {
            ccm_log(CCM_LOG_ERROR, "read: child %d failed: %s\n",
                    cp->pid, strerror(errno));
        }
        break;
    }
}

void ccm_childproc_close(ccm_childproc *cp)
{
    if (cp->pipe.read < 0) return;
    if (close(cp->pipe.read) != 0) {
        ccm_log(CCM_LOG_ERROR, "close: child %d failed: %s\n",
                cp->pid, strerror(errno));
    }
    cp->pipe.read = -1;
}

void ccm_childproc_report(ccm_childproc *cp)
{
    /* NOTE: through stdio, not write(2), so it stays ordered with ccm_log output */
    fwrite(cp->report.items, 1, cp->report.len, stdout);
    ccm_sep(80);
    /* reset the report buffer */
    memset(cp->report.items, 0, cp->report.len);
    cp->report.len = 0;
}


// -----------------------------------------------------------------------------
// ChildProc Manager
// -----------------------------------------------------------------------------
bool ccm_proc_mgr_add_target(ccm_proc_mgr *pm, ccm_target *t)
{
    if (pm->nrunning == pm->maxjobs) return false;
    s32 next_child = pm->nrunning;
    ccm_childproc *cp = &pm->cps[next_child];

    pm->evs[next_child] = 0;

    cp->target = t;
    cp->status = 0;
    cp->cmd = ccm_compile_cmd(pm->spec, t);

    /* O_CLOEXEC: later children must not inherit this job's read end */
    if (pipe2((int*)&cp->pipe, O_NONBLOCK | O_CLOEXEC) < 0) {
        ccm_panic("ccm_proc_mgr_add_target: pipe2 failed, %s\n", strerror(errno));
    }

    pm->pfds[next_child] = (pollfd){ .fd = cp->pipe.read, .events = POLLIN };

    /* forks the child and sets up the pipe */
    if (!ccm_childproc_fork(cp)) {
        ccm_panic("target [%s]: cannot start job\n", t->name);
    }
    ++pm->nrunning;

    return true;
}

void ccm_target_propagate_done(ccm_target const *t, ccm_ring_buffer *ready_queue)
{
    for (s32 i = 0; i < t->revdeps.len; ++i) {
        ccm_target *rt = t->revdeps.items[i];
        /* every dependent of a rebuilt target is dirty, see ccm_proc_mgr_run */
        ccm_assert(rt->dirty && rt->pending > 0);
        if (--rt->pending == 0) {
            ccm_rb_push(ready_queue, rt);
        }
    }
}

// -----------------------------------------------------------------------------
// Build Cache
// -----------------------------------------------------------------------------
u64 ccm_cmd_hash(c8 *const *cmd)
{
    /* FNV-1a, hashing each argument's NUL too so {"ab","c"} != {"a","bc"} */
    u64 h = 0xcbf29ce484222325ull;
    for (; *cmd; ++cmd) {
        for (uc8 const *p = (uc8 const *)*cmd; ; ++p) {
            h ^= *p;
            h *= 0x100000001b3ull;
            if (*p == '\0') break;
        }
    }
    return h;
}

void ccm_cache_load(ccm_cache *c, ccm_arena *arena, c8 const *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        if (errno != ENOENT) {
            ccm_log(CCM_LOG_WARN, "cache: cannot read %s: %s\n", path, strerror(errno));
        }
        return;
    }

    c8 *line = NULL;
    uw  linecap = 0;
    sw  n = 0;
    while ((n = getline(&line, &linecap, f)) > 0) {
        if (line[n - 1] == '\n') line[--n] = '\0';

        c8 *end = NULL;
        errno = 0;
        u64 hash = strtoull(line, &end, 16);
        if (errno != 0 || end == line || *end != ' ' || end[1] == '\0') {
            ccm_log(CCM_LOG_WARN, "cache: ignoring malformed line in %s: %s\n",
                    path, line);
            continue;
        }
        ccm_cache_set(c, ccm_fmt(arena, "%s", end + 1), hash);
    }
    free(line);
    fclose(f);
}

ccm_cache_entry *ccm_cache_find(ccm_cache *c, c8 const *name)
{
    for (s32 i = 0; i < c->len; ++i) {
        if (strcmp(c->items[i].name, name) == 0) return &c->items[i];
    }
    return NULL;
}

void ccm_cache_set(ccm_cache *c, c8 const *name, u64 hash)
{
    ccm_cache_entry *e = ccm_cache_find(c, name);
    if (e != NULL) {
        e->hash = hash;
        return;
    }
    ccm_da_append(c, ((ccm_cache_entry){ .name = name, .hash = hash }));
}

void ccm_cache_remove(ccm_cache *c, c8 const *name)
{
    ccm_cache_entry *e = ccm_cache_find(c, name);
    if (e == NULL) return;
    *e = c->items[--c->len];
}

bool ccm_cache_save(ccm_cache const *c, c8 const *path)
{
    /* write a temporary file and rename it, so a crash never leaves half a cache */
    c8 tmp[PATH_MAX];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (s32)sizeof tmp) {
        ccm_log(CCM_LOG_WARN, "cache: path too long: %s\n", path);
        return false;
    }

    FILE *f = fopen(tmp, "w");
    if (f == NULL) {
        ccm_log(CCM_LOG_WARN, "cache: cannot write %s: %s\n", tmp, strerror(errno));
        return false;
    }
    for (s32 i = 0; i < c->len; ++i) {
        fprintf(f, "%016llx %s\n", (unsigned long long)c->items[i].hash, c->items[i].name);
    }
    bool ok = !ferror(f);
    ok = (fclose(f) == 0) && ok;

    if (!ok || rename(tmp, path) != 0) {
        ccm_log(CCM_LOG_WARN, "cache: cannot save %s: %s\n", path, strerror(errno));
        remove(tmp);
        return false;
    }
    return true;
}

void ccm_cache_deinit(ccm_cache *c)
{
    ccm_free(c->items);
    c->items = NULL;
    c->cap = 0;
    c->len = 0;
}

// -----------------------------------------------------------------------------
// Core
// -----------------------------------------------------------------------------
/* a missing file is never newer: a missing input is the compiler's problem */
ccm_internal bool ccm_file_newer_than(c8 const *path, struct timespec ref)
{
    struct stat st;
    if (stat(path, &st) < 0) return false;
    return st.st_mtim.tv_sec > ref.tv_sec ||
        (st.st_mtim.tv_sec == ref.tv_sec && st.st_mtim.tv_nsec > ref.tv_nsec);
}

bool ccm_target_needs_rebuild(ccm_target const *t)
{
    struct stat outfile_stat;
    if (stat(t->name, &outfile_stat) < 0) {
        return true;
    }
    struct timespec output_mtime = outfile_stat.st_mtim;

    for (s32 i = 0; i < t->sources.len; ++i) {
        if (ccm_file_newer_than(t->sources.items[i], output_mtime)) return true;
    }

    for (s32 i = 0; i < t->watch.len; ++i) {
        if (ccm_file_newer_than(t->watch.items[i], output_mtime)) return true;
    }

    /* a dependency rebuilt by an earlier run that stopped before this target */
    for (s32 i = 0; i < t->deps.len; ++i) {
        if (ccm_file_newer_than(t->deps.items[i]->name, output_mtime)) return true;
    }

    return false;
}

/* expects t->cmdhash to be set */
bool ccm_target_is_dirty(ccm_cache *cache, ccm_target const *t)
{
    ccm_cache_entry const *e = ccm_cache_find(cache, t->name);
    if (e == NULL || e->hash != t->cmdhash) return true;
    return ccm_target_needs_rebuild(t);
}

s32 ccm_spec_schedule_target(ccm_spec *spec, ccm_target *t, ccm_target_dynarray *ta)
{
    if (t->collected) return t->level;
    if (t->visited) {
        ccm_panic("cycle detected: %s\n", t->name);
    }
    t->visited = 1;

    s32 level = 0;
    for (s32 i = 0; i < t->deps.len; ++i) {
        level = ccm_s32_max(level, ccm_spec_schedule_target(spec, t->deps.items[i], ta));
    }
    level += 1;
    t->level = level;
    t->collected = 1;
    /* NOTE: grows, since deps reachable only through other targets are added too */
    ccm_da_append(ta, t);

    return t->level;
}

/* replaces spec->deps with every reachable target, dependencies first */
void ccm_spec_toposort(ccm_spec *spec)
{
    ccm_target_dynarray ta = {0};

    for (s32 i = 0; i < spec->deps.len; ++i) {
        ccm_spec_schedule_target(spec, spec->deps.items[i], &ta);
    }

    /* copy into the arena, spec->deps stays a plain non-owning array */
    ccm_target **items = ccm_arena_alloc(ccm_target *, &spec->arena, ta.len);
    if (ta.len > 0) memcpy(items, ta.items, ta.len * sizeof(*items));
    ccm_free(ta.items);

    spec->deps = (ccm_target_array){ .len = ta.len, .items = items };

    /* reset the DFS marks, so the spec can be sorted again (e.g. clean then build) */
    for (s32 i = 0; i < spec->deps.len; ++i) {
        spec->deps.items[i]->visited = 0;
        spec->deps.items[i]->collected = 0;
    }
}

void ccm_spec_schedule(ccm_spec *spec)
{
    ccm_spec_toposort(spec);

    ccm_target_array ta = spec->deps;
    if (ta.len == 0) return;

    ccm_log(CCM_LOG_INFO, "job schedule: ");
    for (s32 i = 0; i < ta.len - 1; ++i) {
        ccm_log(CCM_LOG_NONE, "{%s: %d} ~~~> ",
                ta.items[i]->name, ta.items[i]->level);
    }
    ccm_log(CCM_LOG_NONE, "{%s: %d}\n",
            ta.items[ta.len - 1]->name,
            ta.items[ta.len - 1]->level);

    ccm_sep(80);
}

void ccm_cmd_print(ccm_arena scratch, c8 **cmd)
{
    s32 len = 0;
    c8 **cmd_copy = cmd;
    for (; *cmd_copy; ++cmd_copy) len += strlen(*cmd_copy) + 1;

    c8 *buf = ccm_arena_alloc(c8, &scratch, len + 1);

    s32 remaining = len + 1;
    c8 *itr_buf = buf;

    cmd_copy = cmd;
    for (; *cmd_copy; ++cmd_copy) {
        s32 n = snprintf(itr_buf, remaining, "%s ", *cmd_copy);
        if (n < 0 || n >= remaining) {
            ccm_log(CCM_LOG_ERROR, "CMD: possible buffer overflow\n");
            return;
        }
        itr_buf += n;
        remaining -= n;
    }
    ccm_log(CCM_LOG_INFO, "CMD: %s\n", buf);
}

c8 **ccm_compile_cmd(ccm_spec *spec, ccm_target const *t)
{
    lll cmd_len = 1             /* compiler */
        + spec->common_opts.len
        + t->pre_opts.len
        + 1                     /* -o */
        + 1                     /* name */
        + t->sources.len
        + t->post_opts.len
        + 1;                    /* NULL terminator */

    c8 **cmd  = ccm_arena_alloc(c8*, &spec->arena, cmd_len);
    cmd_len = 0;
    cmd[cmd_len++] = spec->compiler;

    for (s32 i = 0; i < spec->common_opts.len; ++i) {
        cmd[cmd_len++] = spec->common_opts.items[i];
    }

    for (s32 i = 0; i < t->pre_opts.len; ++i) {
        cmd[cmd_len++] = t->pre_opts.items[i];
    }

    cmd[cmd_len++] = spec->output_flag;
    cmd[cmd_len++] = t->name;

    for (s32 i = 0; i < t->sources.len; ++i) {
        cmd[cmd_len++] = t->sources.items[i];
    }

    for (s32 i = 0; i < t->post_opts.len; ++i) {
        cmd[cmd_len++] = t->post_opts.items[i];
    }
    cmd[cmd_len++] = NULL;

    return cmd;
}

void ccm_proc_mgr_pub_ev(ccm_proc_mgr *pm)
{
    ccm_childproc *cps = pm->cps;
    pollfd *pfds       = pm->pfds;
    ccm_event *evs     = pm->evs;
    s32 nrunning       = pm->nrunning;

    s32 nready = poll(pfds, nrunning, pm->timeout);
    if (nready == -1) {
        ccm_panic("poll: polling bootstrap child proc failed with error %s\n",
                  strerror(errno));
    }

    ccm_assert(nready <= nrunning);

    for (s32 i = 0; nready && i < nrunning; ++i) {
        /* NOTE: copied, so clearing pfds[i] below cannot hide POLLERR */
        s16 revents = pfds[i].revents;
        if (revents == 0) continue;
        pfds[i].revents = 0;

        if (revents & POLLIN) {
            evs[i] |= CCM_EVENT_POLLIN;
        }
        if (revents & POLLERR) {
            evs[i] |= CCM_EVENT_POLLERR;
        }
        if (revents & POLLHUP) {
            /* stop polling it, the caller drains and closes the read end */
            evs[i] |= CCM_EVENT_POLLHUP;
            pfds[i].events = 0;
            pfds[i].fd = -1;
        }

        --nready;
    }

    for (s32 i = 0; i < nrunning; ++i) {
        s32 ret = waitpid(cps[i].pid, &cps[i].status, WNOHANG);

        if (ret == -1) {
            if (errno == EINTR) {
                evs[i] |= CCM_EVENT_WAIT_PENDING;
                continue;
            }
            if (errno == ECHILD) {
                ccm_panic("Target [%s]: invalid child process\n", cps[i].target->name);
            }
            evs[i] |= CCM_EVENT_WAIT_ERROR;
            continue;
        }

        if (ret == 0) {
            evs[i] |= CCM_EVENT_WAIT_PENDING;
            continue;
        }

        if (WIFEXITED(cps[i].status)) {
            evs[i] |= CCM_EVENT_WAIT_DONE;
        } else if (WIFSIGNALED(cps[i].status)) {
            evs[i] |= CCM_EVENT_WAIT_TERM;
        }
    }
}

ccm_internal void ccm_status_str(c8 *buf, uw n, ccm_event ev, s32 status)
{
    if (ev & CCM_EVENT_WAIT_ERROR) {
        snprintf(buf, n, "waitpid failed");
    } else if (ev & CCM_EVENT_WAIT_TERM) {
        snprintf(buf, n, "killed by signal %d", WTERMSIG(status));
    } else {
        snprintf(buf, n, "exit code %d", WEXITSTATUS(status));
    }
}

bool ccm_proc_mgr_run(ccm_proc_mgr *pm)
{
    ccm_spec      *spec = pm->spec;
    ccm_childproc *cps  = pm->cps;
    pollfd        *pfds = pm->pfds;
    ccm_event     *evs  = pm->evs;

    /* sorts dependencies first, detects cycles, removes duplicates, and adds
     * targets reachable only through others */
    ccm_spec_schedule(spec);

    /* compute dependent arrays before any call to ccm_target_propagate_done */
    ccm_compute_dependents(spec);

    /* sized after scheduling: every target enters the queue at most once */
    ccm_ring_buffer ready_queue = ccm_init_rb(&spec->arena, spec->deps.len);

    ccm_cache cache = {0};
    ccm_cache_load(&cache, &spec->arena, CCM_CACHE_FILE);

    s32 ndirty = 0;
    for (s32 i = 0; i < spec->deps.len; ++i) {
        /* NOTE
         * Caching is decided here, before any job starts. spec->deps is
         * topologically sorted, so every dependency of t has already been
         * decided when t is reached.
         *
         * t is dirty (rebuilt in this run) when
         *   - one of its dependencies is dirty: t must be rebuilt after it, or
         *   - its own inputs changed, see ccm_target_is_dirty: missing output,
         *     a source/watch/dependency output newer than the output, or a
         *     compile command different from the one recorded in the cache.
         *
         * Only dirty targets take part in the event loop. t->pending counts its
         * dirty dependencies; a dirty target with none is ready right away, the
         * rest are pushed by ccm_target_propagate_done when their last pending
         * dependency finishes. Clean targets are never queued and never counted.
         */
        ccm_target *t = spec->deps.items[i];
        t->pending = 0;
        t->done    = false;
        t->failed  = false;
        for (s32 j = 0; j < t->deps.len; ++j) {
            if (t->deps.items[j]->dirty) ++t->pending;
        }
        t->cmdhash = ccm_cmd_hash(ccm_compile_cmd(spec, t));
        t->dirty   = t->pending > 0 || ccm_target_is_dirty(&cache, t);

        if (!t->dirty) {
            ccm_log(CCM_LOG_INFO, "Target [%s] upto date, skip rebuild\n", t->name);
            ccm_sep(80);
            continue;
        }
        ++ndirty;
        if (t->pending == 0) ccm_rb_push(&ready_queue, t);
    }

    s32 nbuilt  = 0;
    s32 nfailed = 0;
    s32 done_mask = (CCM_EVENT_WAIT_DONE | CCM_EVENT_WAIT_ERROR | CCM_EVENT_WAIT_TERM);

    /* after the first failure no new job is started, running ones are waited for */
    while (pm->nrunning > 0 || (nfailed == 0 && ready_queue.len > 0)) {
#ifdef CCM_INTERNAL_DEBUG
        ccm_rb_print(&ready_queue);
#endif
        while (nfailed == 0 && ready_queue.len > 0 && pm->nrunning < pm->maxjobs) {
            ccm_proc_mgr_add_target(pm, ccm_rb_pop(&ready_queue));
        }

#ifdef CCM_INTERNAL_DEBUG
        ccm_log(CCM_LOG_DEBUG, "proc_mgr: nrunning = %d\n", pm->nrunning);
#endif
        /* reset events */
        for (s32 i = 0; i < pm->nrunning; ++i) evs[i] = 0;

        ccm_proc_mgr_pub_ev(pm);

        for (s32 i = 0; i < pm->nrunning; ++i) {
            ccm_childproc *cp = &cps[i];

            if (evs[i] & (CCM_EVENT_POLLIN | CCM_EVENT_POLLHUP)) {
                ccm_childproc_read(cp);
            }
            if (evs[i] & CCM_EVENT_POLLHUP) {
                ccm_childproc_close(cp);
            }
            if (!(evs[i] & done_mask)) continue;

            /* the child may exit between poll and waitpid: drain what is left */
            ccm_childproc_read(cp);
            ccm_childproc_close(cp);

            ccm_target *t = cp->target;
            bool ok = (evs[i] & CCM_EVENT_WAIT_DONE) && WEXITSTATUS(cp->status) == 0;
            f64 ms  = ccm_now_ms() - cp->start_ms;

            if (ok) {
                ccm_log(CCM_LOG_INFO, "Target [%s], job [%d] done in %.1f ms\n",
                        t->name, cp->pid, ms);
            } else {
                c8 why[64];
                ccm_status_str(why, sizeof why, evs[i], cp->status);
                ccm_log(CCM_LOG_ERROR, "Target [%s], job [%d] FAILED (%s) after %.1f ms\n",
                        t->name, cp->pid, why, ms);
            }
            ccm_as_scratch_arena(spec->arena) {
                ccm_log(CCM_LOG_INFO, "CMD: %s\n", ccm_concat(&spec->arena, cp->cmd));
            }
            ccm_childproc_report(cp);

            if (ok) {
                t->done = true;
                ++nbuilt;
                ccm_cache_set(&cache, t->name, t->cmdhash);
                /* update the ready queue with targets in current target dependent list */
                ccm_target_propagate_done(t, &ready_queue);
            } else {
                t->failed = true;
                ++nfailed;
                /* forget it, so the next run rebuilds it even if an output was left */
                ccm_cache_remove(&cache, t->name);
            }

            ccm_swap(ccm_childproc, cps[i], cps[pm->nrunning - 1]);
            ccm_swap(pollfd, pfds[i], pfds[pm->nrunning - 1]);
            ccm_swap(ccm_event, evs[i], evs[pm->nrunning - 1]);
            --pm->nrunning;
            --i;
        }
    }

    s32 nskipped = ndirty - nbuilt - nfailed;
    for (s32 i = 0; nskipped > 0 && i < spec->deps.len; ++i) {
        ccm_target const *t = spec->deps.items[i];
        if (t->dirty && !t->done && !t->failed) {
            ccm_log(CCM_LOG_WARN, "Target [%s] not built, a job failed\n", t->name);
        }
    }
    ccm_log(nfailed > 0 ? CCM_LOG_ERROR : CCM_LOG_INFO,
            "build %s: %d rebuilt, %d up to date, %d failed, %d not built\n",
            nfailed > 0 ? "failed" : "succeeded",
            nbuilt, (s32)spec->deps.len - ndirty, nfailed, nskipped);

    ccm_cache_save(&cache, CCM_CACHE_FILE);
    ccm_cache_deinit(&cache);

    return nfailed == 0;
}

ccm_proc_mgr ccm_proc_mgr_init(ccm_spec *spec, s32 timeout)
{
    s32 maxjobs = spec->j > 0 ? spec->j : 1;    /* j = 0 would never start a job */
    ccm_proc_mgr pm = {
        .maxjobs  = maxjobs,
        .nrunning = 0,
        .timeout  = timeout,
        .spec = spec,
        .evs  = ccm_arena_alloc(ccm_event,     &spec->arena, maxjobs),
        .cps  = ccm_arena_alloc(ccm_childproc, &spec->arena, maxjobs),
        .pfds = ccm_arena_alloc(pollfd,        &spec->arena, maxjobs),
    };

    for (s32 i = 0; i < pm.maxjobs; ++i) {
        ccm_da_init(&pm.cps[i].report, CCM_CHILDPROC_REPORT_BUF_CAP, CCM_ZERO_MEM);
    }

    return pm;
}

void ccm_proc_mgr_deinit(ccm_proc_mgr *pm)
{
    /* Note the order,
     * cps are allocated from the arena, so we must free them first
     */
    for (s32 i = 0; i < pm->maxjobs; ++i) ccm_da_deinit(&pm->cps[i].report);
}


#ifndef CCM_BOOTSTRAP_FLAGS
#define CCM_BOOTSTRAP_FLAGS                                     \
    "-Wall", "-Wextra", "-Werror", "-g0", "-O0", "-pipe",       \
    "-fsanitize=undefined,address,bounds"
#endif /* CCM_BOOTSTRAP_FLAGS */

#ifndef CCM_BOOTSTRAP_TIMEOUT
#define CCM_BOOTSTRAP_TIMEOUT 100
#endif /* CCM_BOOTSTRAP_TIMEOUT */

void ccm_bootstrap(s32 argc, c8 **argv)
{
    ccm_unused(argc);
    ccm_target bootstrap = {
        .name = "./ccm",
        .sources = ccm_str8_array("ccm.c"),
        /* NOTE: __FILE__ is this header's path as ccm.c included it (e.g.
         * "../ccm.h"), so edits to the header are seen wherever it lives */
        .watch   = ccm_str8_array(__FILE__),
    };

    ccm_spec spec = {
        .compiler = "cc",
        .output_flag = "-o",
        .common_opts = ccm_str8_array(CCM_BOOTSTRAP_FLAGS),
        .arena = ccm_arena_init(CCM_ARENA_DEFAULT_CAP),
        .deps = ccm_deps_array(&bootstrap),
        .j = 1,
    };

    /* NOTE
     * the following check is needed outside proc_mgr_run due to the renaming of
     * the executable to avoid overwriting it.
     */
    ccm_cache cache = {0};
    ccm_cache_load(&cache, &spec.arena, CCM_CACHE_FILE);
    bootstrap.cmdhash = ccm_cmd_hash(ccm_compile_cmd(&spec, &bootstrap));
    bool dirty = ccm_target_is_dirty(&cache, &bootstrap);
    ccm_cache_deinit(&cache);

    if (!dirty) {
        ccm_log(CCM_LOG_INFO,
                "Target [%s] upto date, skip rebuild\n",
                bootstrap.name);
        ccm_arena_deinit(&spec.arena);
        return;
    }

    c8 *tmpname = ccm_fmt(&spec.arena, "%s.old", bootstrap.name);
    rename(bootstrap.name, tmpname);

    ccm_proc_mgr pm = ccm_proc_mgr_init(&spec, CCM_BOOTSTRAP_TIMEOUT);
    bool ok = ccm_proc_mgr_run(&pm);
    ccm_proc_mgr_deinit(&pm);

    if (!ok) {
        ccm_log(CCM_LOG_ERROR, "bootstrap failed\n");
        rename(tmpname, bootstrap.name);
        ccm_arena_deinit(&spec.arena);
        exit(EXIT_FAILURE);
    }
    ccm_arena_deinit(&spec.arena);

    ccm_log(CCM_LOG_INFO, "bootstrap succeeded\n");
    /* execvp drops unflushed stdio buffers */
    fflush(stdout);
    execvp(bootstrap.name, argv);
    ccm_panic("bootstrap: execvp failed: %s\n", strerror(errno));
    exit(1);
}

void ccm_compute_dependents(ccm_spec *spec)
{
    for (s32 i = 0; i < spec->deps.len; ++i) spec->deps.items[i]->revdeps.len = 0;

    for (s32 i = 0; i < spec->deps.len; ++i) {
        ccm_target *t = spec->deps.items[i];
        for (s32 j = 0; j < t->deps.len; ++j) {
            ccm_target *dep = t->deps.items[j];
            dep->revdeps.len += 1;
        }
    }

    for (s32 i = 0; i < spec->deps.len; ++i) {
        ccm_target *t = spec->deps.items[i];
        t->revdeps.items = ccm_arena_alloc(ccm_target *, &spec->arena, t->revdeps.len);
        t->revdeps.len = 0;
    }

    for (s32 i = 0; i < spec->deps.len; ++i) {
        ccm_target *t = spec->deps.items[i];
        for (s32 j = 0; j < t->deps.len; ++j) {
            ccm_target *dep = t->deps.items[j];
            dep->revdeps.items[dep->revdeps.len++] = t;
        }
    }
}

ccm_ring_buffer ccm_init_rb(ccm_arena *arena, lll cap)
{
    ccm_ring_buffer ready_queue = {
        .cap = cap,
        .len = 0,
        .read = 0,
        .write = 0,
        .items = ccm_arena_alloc(ccm_rbvalue_t, arena, cap),
    };
    return ready_queue;
}

#ifndef CCM_DEFAULT_TIMEOUT
#define CCM_DEFAULT_TIMEOUT 100
#endif

bool ccm_spec_build(ccm_spec *spec)
{
    ccm_proc_mgr pm = ccm_proc_mgr_init(spec, CCM_DEFAULT_TIMEOUT);
    /* this is where the ready-queue is populated and consumed */
    bool ok = ccm_proc_mgr_run(&pm);
    ccm_proc_mgr_deinit(&pm);

#ifdef CCM_STATS
    ccm_stats();
#endif  /* CCM_STATS */
    return ok;
}

bool ccm_spec_clean(ccm_spec *spec)
{
    /* sorting also collects the targets reachable only through others */
    ccm_spec_toposort(spec);

    ccm_cache cache = {0};
    ccm_cache_load(&cache, &spec->arena, CCM_CACHE_FILE);

    bool ok = true;
    for (s32 i = 0; i < spec->deps.len; ++i) {
        c8 const *name = spec->deps.items[i]->name;
        if (remove(name) == -1 && errno != ENOENT) {
            ccm_log(CCM_LOG_ERROR, "rm %s failed: %s\n", name, strerror(errno));
            ok = false;
            continue;
        }
        ccm_cache_remove(&cache, name);
    }

    ccm_cache_save(&cache, CCM_CACHE_FILE);
    ccm_cache_deinit(&cache);
    return ok;
}

c8* ccm_shift_args(s32 *argc, c8 ***argv)
{
    c8 *r = (*argv)[0];
    --(*argc);
    ++(*argv);
    return r;
}

#endif /* CCM_IMPLEMENTATION */

// -----------------------------------------------------------------------------
// Emacs Local Variables
// -----------------------------------------------------------------------------
/* outline-minor-mode folds the file by section title; the file opens with
 * every section collapsed (C-c @ C-a shows everything again).
 *
 * outline-default-state is not a safe local variable, so Emacs asks once
 * before applying it. Press ! to remember the answer, or add to your init:
 *   (add-to-list 'safe-local-variable-values
 *                '(outline-default-state . outline-show-only-headings))
 * It must come before the eval line: the mode reads it when it is enabled. */
/*
 * Local Variables:
 * outline-regexp: "// \\(?:\\[[0-9]+\\] \\)?[A-Z][[:alnum:] &]*$"
 * outline-default-state: outline-show-only-headings
 * eval: (outline-minor-mode 1)
 * End:
 */
