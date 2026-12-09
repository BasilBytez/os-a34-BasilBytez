// User-level thread library (A3 Part 2).
//
// All threads live inside one xv6 process; the kernel does not know
// they exist. Scheduling is cooperative: a thread runs until it calls
// thread_yield(), thread_join(), mutex_lock() on a held lock, or
// thread_exit(). The register switch is thread_switch() in
// user/uthread_switch.S.

#include "kernel/types.h"
#include "user/user.h"
#include "user/uthread.h"

#define MAXTHREAD 8     // threads at a time, counting thread 0
#define STACKSIZE 8192  // bytes of stack for each new thread

// Callee-saved registers, saved by thread_switch() while a thread is
// not running. The layout must match user/uthread_switch.S.
struct context {
  uint64 ra;
  uint64 sp;
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

enum tstate {
  T_FREE,     // slot unused
  T_RUNNABLE, // alive: running now, or ready to run
  T_EXITED,   // finished, waiting for thread_join() to free the slot
};

struct thread {
  struct context context;
  enum tstate state;
  int gen;              // bumped on each create, so a joiner can tell
                        // if the slot was freed and reused meanwhile
  char *stack;          // malloc()ed stack; 0 for thread 0
  void (*fn)(void *);   // start function and its argument
  void *arg;
};

void thread_switch(struct context *old, struct context *new);

static struct thread threads[MAXTHREAD];
static int current;     // id of the running thread
static int initialized;

// The id of the next RUNNABLE thread after the current one, in id
// order, wrapping around; -1 if no other thread is runnable.
static int
next_runnable(void)
{
  for (int i = 1; i < MAXTHREAD; i++) {
    int id = (current + i) % MAXTHREAD;
    if (threads[id].state == T_RUNNABLE)
      return id;
  }
  return -1;
}

// Make thread id the current thread and switch to it.
static void
switch_to(int id)
{
  int old = current;

  current = id;
  thread_switch(&threads[old].context, &threads[id].context);
}

// A new thread's first thread_switch() "returns" here, on the
// thread's own stack. Run the thread's function; if it returns,
// the thread exits.
static void
thread_start(void)
{
  struct thread *t = &threads[current];

  t->fn(t->arg);
  thread_exit();
}

// Turn the calling code (main) into thread 0.
// The spec says to call it once. If thread 0 calls it again, it
// starts over with an empty table: the other threads are dropped and
// their stacks freed (safe, since none of them is running).
void
thread_init(void)
{
  if (initialized) {
    if (current != 0)
      return;
    for (int id = 1; id < MAXTHREAD; id++)
      if (threads[id].stack)
        free(threads[id].stack);
  }
  memset(threads, 0, sizeof(threads));
  threads[0].state = T_RUNNABLE;
  current = 0;
  initialized = 1;
}

// Start a thread that runs fn(arg). It does not run until some
// thread yields. Returns its id (1 to 7), or -1 if all slots are
// in use (or there is no memory for its stack).
int
thread_create(void (*fn)(void *), void *arg)
{
  struct thread *t;
  char *stack;

  if (!initialized)
    thread_init();

  for (int id = 1; id < MAXTHREAD; id++) {
    t = &threads[id];
    if (t->state != T_FREE)
      continue;
    if ((stack = malloc(STACKSIZE)) == 0)
      return -1;
    memset(&t->context, 0, sizeof(t->context));
    t->stack = stack;
    t->fn = fn;
    t->arg = arg;
    t->gen++;
    // first switch "returns" into thread_start, on the top of the new
    // stack (stacks grow down; RISC-V wants sp 16-byte aligned).
    t->context.ra = (uint64)thread_start;
    t->context.sp = ((uint64)stack + STACKSIZE) & ~0xFUL;
    t->state = T_RUNNABLE;
    return id;
  }
  return -1;
}

// Switch to the next runnable thread in id order, starting after the
// current one. Returns at once if no other thread is runnable.
void
thread_yield(void)
{
  int next;

  if (!initialized)
    return;
  if ((next = next_runnable()) < 0)
    return;
  switch_to(next);
}

// End the current thread. Its slot stays in use until thread_join()
// frees it. If no thread is left to run, the whole process exits.
void
thread_exit(void)
{
  int next;

  if (!initialized)
    exit(0);
  threads[current].state = T_EXITED;
  if ((next = next_runnable()) < 0)
    exit(0);
  switch_to(next);
  // an exited thread is never switched back to.
  exit(1);
}

// Wait (by yielding) until thread tid has exited, then free its slot.
// Returns 0, or -1 if tid is not an existing thread or is the caller.
int
thread_join(int tid)
{
  struct thread *t;
  int gen;

  if (!initialized || tid < 0 || tid >= MAXTHREAD || tid == current)
    return -1;
  t = &threads[tid];
  if (t->state == T_FREE)
    return -1;

  gen = t->gen;
  while (t->state == T_RUNNABLE && t->gen == gen)
    thread_yield();
  if (t->state != T_EXITED || t->gen != gen)
    return -1; // another joiner freed it first

  // the exited thread is not running on its stack anymore.
  if (t->stack)
    free(t->stack);
  t->stack = 0;
  t->state = T_FREE;
  return 0;
}

// The id of the calling thread.
int
thread_self(void)
{
  return current;
}

// Take the lock, yielding to other threads while it is held.
// The atomic test-and-set makes checking and taking the lock one
// step, so no other thread (or CPU) can take it in between.
void
mutex_lock(struct mutex *m)
{
  while (__sync_lock_test_and_set(&m->locked, 1) != 0)
    thread_yield();
}

// Release the lock.
void
mutex_unlock(struct mutex *m)
{
  __sync_lock_release(&m->locked);
}
