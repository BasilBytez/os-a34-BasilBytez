// User-level threads and mutexes (A3 Part 2).
// Implemented in user/uthread.c and user/uthread_switch.S.
// Cooperative: threads switch only when one calls into this library.

#ifndef UTHREAD_H
#define UTHREAD_H

void thread_init(void);
int thread_create(void (*fn)(void *), void *arg);
void thread_yield(void);
void thread_exit(void) __attribute__((noreturn));
int thread_join(int tid);
int thread_self(void);

struct mutex {
  int locked;
};

void mutex_lock(struct mutex *m);
void mutex_unlock(struct mutex *m);

// The context switch (user/uthread_switch.S): saves ra, sp and s0-s11
// in old and loads them from new. struct context is private to
// user/uthread.c (same layout as the kernel's).
struct context;
void thread_switch(struct context *old, struct context *new);

#endif
