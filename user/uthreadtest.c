// uthreadtest - checks the user-level thread library (A3 Part 2).
//
// Each test group runs in its own child process, so it starts with a
// fresh thread table. Prints "ok: ..." or "FAIL: ..." per check, then
// "uthreadtest: OK" or "uthreadtest: FAILED".

#include "kernel/types.h"
#include "user/user.h"
#include "user/uthread.h"

int failures = 0;

void
check(int passed, char *what)
{
  if (passed) {
    printf("ok: %s\n", what);
  } else {
    printf("FAIL: %s\n", what);
    failures++;
  }
}

// ---- a log of which thread ran, to check scheduling order ----
char trace[128];
int ntrace;

void
log_self(void)
{
  if (ntrace < sizeof(trace) - 1)
    trace[ntrace++] = '0' + thread_self();
  trace[ntrace] = 0;
}

// ---- thread bodies ----
int ran;

void
set_ran(void *arg)
{
  ran = (int)(uint64)arg;
}

// log, yield, repeat (uint64)arg times
void
logger(void *arg)
{
  for (int i = 0; i < (int)(uint64)arg; i++) {
    log_self();
    thread_yield();
  }
}

void
spin_forever(void *arg)
{
  for (;;)
    thread_yield();
}

// ---------------------------------------------------------------
void
test_basic(void)
{
  thread_init();
  check(thread_self() == 0, "main is thread 0");

  thread_yield();
  check(thread_self() == 0, "yield with no other thread returns");

  ran = 0;
  int t = thread_create(set_ran, (void *)7);
  check(t == 1, "first thread gets id 1");
  check(ran == 0, "new thread does not run before a yield");
  thread_yield();
  check(ran == 7, "new thread runs fn(arg) after a yield");
  check(thread_join(t) == 0, "join an exited thread returns 0");
  check(thread_join(t) == -1, "second join of the same thread returns -1");

  check(thread_join(0) == -1, "join self (thread 0) returns -1");
  check(thread_join(-1) == -1, "join -1 returns -1");
  check(thread_join(8) == -1, "join 8 returns -1");
  check(thread_join(100) == -1, "join 100 returns -1");
  check(thread_join(3) == -1, "join an unused slot returns -1");

  // join of a thread that has not run yet: it runs to completion
  ran = 0;
  t = thread_create(set_ran, (void *)3);
  check(thread_join(t) == 0 && ran == 3, "join runs a not-yet-started thread");
}

void
test_limits(void)
{
  int ids[8];

  thread_init();
  int inorder = 1;
  for (int i = 1; i <= 7; i++) {
    ids[i] = thread_create(set_ran, (void *)(uint64)i);
    if (ids[i] != i)
      inorder = 0;
  }
  check(inorder, "seven threads get ids 1..7");
  check(thread_create(set_ran, 0) == -1, "eighth create returns -1");
  int joined = 1;
  for (int i = 1; i <= 7; i++)
    if (thread_join(ids[i]) != 0)
      joined = 0;
  check(joined, "join all seven returns 0");

  // exited but not joined threads still hold their slots
  for (int i = 1; i <= 7; i++)
    thread_create(set_ran, 0);
  thread_yield(); // all seven run and exit
  check(thread_create(set_ran, 0) == -1, "exited, unjoined threads keep slots");
  check(thread_join(5) == 0, "join 5");
  check(thread_create(set_ran, 0) == 5, "the freed slot 5 is reused");

  // reuse many times: stacks are freed and slots recycled
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  int ok = 1;
  for (int round = 0; round < 200; round++) {
    int t = thread_create(set_ran, (void *)(uint64)round);
    if (t != 1 || thread_join(t) != 0 || ran != round)
      ok = 0;
  }
  check(ok, "200 create/join cycles reuse slot 1");
}

void
test_order(void)
{
  thread_init();

  ntrace = 0;
  thread_create(logger, (void *)3);
  thread_create(logger, (void *)3);
  thread_create(logger, (void *)3);
  for (int i = 0; i < 3; i++) {
    log_self();
    thread_yield();
  }
  for (int i = 1; i <= 3; i++)
    thread_join(i);
  printf("trace: %s\n", trace);
  check(strcmp(trace, "012301230123") == 0, "yield runs threads in id order");

  // the next thread is chosen starting after the current one
  ntrace = 0;
  thread_create(logger, (void *)2); // 1
  thread_create(logger, (void *)2); // 2
  thread_create(logger, (void *)2); // 3
  thread_join(2);
  thread_join(1);
  thread_join(3);
  printf("trace: %s\n", trace);
  check(strcmp(trace, "123123") == 0, "join yields to threads in id order");

  // exited threads are skipped; wrap from 3 back to 1, not 0 first
  // when 0 is waiting in join on a thread that is still runnable
  ntrace = 0;
  thread_create(logger, (void *)1); // 1: logs once
  thread_create(logger, (void *)3); // 2: logs 3 times
  thread_create(logger, (void *)2); // 3: logs twice
  thread_join(2);
  thread_join(1);
  thread_join(3);
  printf("trace: %s\n", trace);
  check(strcmp(trace, "123232") == 0, "exited threads are skipped");

  // lowest free id is used: 1 and 3 busy -> 2
  int a = thread_create(spin_forever, 0);
  int b = thread_create(set_ran, 0);
  int c = thread_create(spin_forever, 0);
  check(a == 1 && b == 2 && c == 3, "ids 1, 2, 3");
  thread_yield(); // b runs and exits
  check(thread_join(b) == 0, "join 2");
  check(thread_create(set_ran, 0) == 2, "lowest free id (2) is reused");
}

int after_exit;

void
nested_exit(void)
{
  thread_exit();
}

void
exiter(void *arg)
{
  nested_exit();
  after_exit = 1; // never reached
}

int join_target;
int join_result;
int target_done;

void
slow(void *arg)
{
  for (int i = 0; i < 5; i++)
    thread_yield();
  target_done = 1;
}

void
joiner(void *arg)
{
  join_result = thread_join(join_target);
  check(target_done, "joiner returns only after its target finished");
}

int self_join;

void
join_myself(void *arg)
{
  self_join = thread_join(thread_self());
}

void
test_exit_join(void)
{
  thread_init();

  after_exit = 0;
  int t = thread_create(exiter, 0);
  thread_yield();
  check(thread_join(t) == 0 && after_exit == 0,
        "thread_exit from a nested call ends the thread");

  target_done = 0;
  join_result = -2;
  join_target = thread_create(slow, 0);
  int j = thread_create(joiner, 0);
  check(thread_join(j) == 0, "join the joiner");
  check(join_result == 0, "a non-zero thread can join another thread");
  check(thread_join(join_target) == -1, "target already joined: -1");

  self_join = 0;
  t = thread_create(join_myself, 0);
  thread_join(t);
  check(self_join == -1, "a thread joining itself gets -1");

  // two joiners on the same target: one gets 0, the other -1
  target_done = 0;
  join_target = thread_create(slow, 0);
  int j1 = thread_create(joiner, 0);
  int r0 = thread_join(join_target);
  thread_join(j1);
  check((r0 == 0) != (join_result == 0), "only one of two joiners succeeds");
}

// keeps a big local array and callee-saved values across yields;
// they must survive while other threads run on their own stacks.
int stack_ok[8];

void
stack_user(void *arg)
{
  int id = thread_self();
  volatile char buf[7000];
  uint64 a = 0x1111111111111111UL * id;
  uint64 b = a ^ 0x5555;
  uint64 c = a + 12345;

  for (int i = 0; i < sizeof(buf); i++)
    buf[i] = (char)(id * 7 + i);
  for (int round = 0; round < 5; round++)
    thread_yield();
  int good = 1;
  for (int i = 0; i < sizeof(buf); i++)
    if (buf[i] != (char)(id * 7 + i))
      good = 0;
  if (a != 0x1111111111111111UL * id || b != (a ^ 0x5555) || c != a + 12345)
    good = 0;
  stack_ok[id] = good;
}

// recursion that uses most of an 8 KB stack, interleaved with yields
int
deep(int n)
{
  volatile char pad[64];
  pad[0] = n;
  if (n == 0) {
    thread_yield();
    return 0;
  }
  return deep(n - 1) + 1 + pad[0] - n;
}

int deep_ok[8];

void
deep_user(void *arg)
{
  deep_ok[thread_self()] = (deep(60) == 60);
}

void
test_stacks(void)
{
  thread_init();
  for (int i = 1; i <= 7; i++)
    thread_create(stack_user, 0);
  uint64 x = 42; // thread 0's own locals survive too
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  int good = 1;
  for (int i = 1; i <= 7; i++)
    good = good && stack_ok[i];
  check(good, "7 threads keep 7000-byte stacks intact across switches");
  check(x == 42, "thread 0's stack is intact");

  for (int i = 1; i <= 7; i++)
    thread_create(deep_user, 0);
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  good = 1;
  for (int i = 1; i <= 7; i++)
    good = good && deep_ok[i];
  check(good, "deep recursion on each thread's stack");
}

struct mutex m;
int counter;
int inside;
int overlap;

void
locker(void *arg)
{
  for (int i = 0; i < 50; i++) {
    mutex_lock(&m);
    if (inside)
      overlap = 1;
    inside = 1;
    int v = counter;
    thread_yield(); // others run while we hold the lock
    counter = v + 1;
    inside = 0;
    mutex_unlock(&m);
    thread_yield();
  }
}

void
test_mutex(void)
{
  thread_init();
  check(m.locked == 0, "mutex starts unlocked");
  mutex_lock(&m);
  check(m.locked != 0, "mutex_lock sets locked");
  mutex_unlock(&m);
  check(m.locked == 0, "mutex_unlock clears locked");

  for (int i = 1; i <= 7; i++)
    thread_create(locker, 0);
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  printf("counter = %d\n", counter);
  check(counter == 7 * 50, "no lost updates under the mutex");
  check(!overlap, "never two threads in the critical section");
}

// ---- process-level behaviour (each in its own child) ----
void
child_main_returns(void)
{
  // thread 0 exiting the process ends every thread
  thread_init();
  thread_create(spin_forever, 0);
  thread_yield();
  exit(5);
}

void
exit42(void *arg)
{
  exit(42);
}

void
child_t0_exits(void)
{
  // thread 0 calls thread_exit(); thread 1 keeps the process alive
  thread_init();
  thread_create(exit42, 0);
  thread_exit();
}

void
child_all_exit(void)
{
  // the last thread to exit ends the process
  thread_init();
  thread_create(set_ran, 0);
  thread_exit();
}

void
child_no_init_create(void)
{
  // thread_create before thread_init still works
  ran = 0;
  int t = thread_create(set_ran, (void *)9);
  thread_yield();
  exit(t == 1 && ran == 9 && thread_join(t) == 0 ? 0 : 1);
}

int
run_child(void (*f)(void))
{
  int pid = fork();
  if (pid < 0) {
    printf("FAIL: fork\n");
    exit(1);
  }
  if (pid == 0) {
    f();
    exit(failures == 0 ? 0 : 1);
  }
  int xs = -1;
  wait(&xs);
  return xs;
}

int
main(int argc, char *argv[])
{
  int bad = 0;

  bad += run_child(test_basic) != 0;
  bad += run_child(test_limits) != 0;
  bad += run_child(test_order) != 0;
  bad += run_child(test_exit_join) != 0;
  bad += run_child(test_stacks) != 0;
  bad += run_child(test_mutex) != 0;

  check(run_child(child_main_returns) == 5, "exit() from thread 0 ends the process");
  check(run_child(child_t0_exits) == 42, "thread 0 thread_exit: others keep running");
  check(run_child(child_all_exit) == 0, "last thread_exit ends the process (status 0)");
  check(run_child(child_no_init_create) == 0, "create without thread_init works");

  if (bad == 0 && failures == 0) {
    printf("uthreadtest: OK\n");
    exit(0);
  }
  printf("uthreadtest: FAILED\n");
  exit(1);
}
