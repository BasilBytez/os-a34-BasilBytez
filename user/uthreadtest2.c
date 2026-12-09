// uthreadtest2 - deeper checks of the user-level thread library
// (A3 Part 2), beyond uthreadtest:
//   - every callee-saved register (s0-s11) survives a switch, checked
//     in assembly so the compiler cannot hide a bug,
//   - thread_switch() on its own, without the library,
//   - new threads start with a 16-byte aligned sp on their own stack,
//   - process-level cases: join(0), exit() from a non-zero thread,
//   - a long randomized run where every scheduling decision is
//     compared with a model of the spec.
// Each group runs in its own child process. Prints "ok: ..." or
// "FAIL: ...", then "uthreadtest2: OK" or "uthreadtest2: FAILED".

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

// ---------------------------------------------------------------
// int regcheck(uint64 seed): put seed+k in sk for k = 0..11, call
// thread_yield(), and return how many of s0-s11 no longer hold
// their values. Restores the caller's registers.
int regcheck(uint64 seed);
asm(".text\n"
    ".globl regcheck\n"
    "regcheck:\n"
    "  addi sp, sp, -112\n"
    "  sd ra, 0(sp)\n"
    "  sd s0, 8(sp)\n"
    "  sd s1, 16(sp)\n"
    "  sd s2, 24(sp)\n"
    "  sd s3, 32(sp)\n"
    "  sd s4, 40(sp)\n"
    "  sd s5, 48(sp)\n"
    "  sd s6, 56(sp)\n"
    "  sd s7, 64(sp)\n"
    "  sd s8, 72(sp)\n"
    "  sd s9, 80(sp)\n"
    "  sd s10, 88(sp)\n"
    "  sd s11, 96(sp)\n"
    "  sd a0, 104(sp)\n"
    "  addi s0, a0, 0\n"
    "  addi s1, a0, 1\n"
    "  addi s2, a0, 2\n"
    "  addi s3, a0, 3\n"
    "  addi s4, a0, 4\n"
    "  addi s5, a0, 5\n"
    "  addi s6, a0, 6\n"
    "  addi s7, a0, 7\n"
    "  addi s8, a0, 8\n"
    "  addi s9, a0, 9\n"
    "  addi s10, a0, 10\n"
    "  addi s11, a0, 11\n"
    "  call thread_yield\n"
    "  ld t0, 104(sp)\n"
    "  li a0, 0\n"
    "  addi t1, t0, 0\n"
    "  beq s0, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 1\n"
    "  beq s1, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 2\n"
    "  beq s2, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 3\n"
    "  beq s3, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 4\n"
    "  beq s4, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 5\n"
    "  beq s5, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 6\n"
    "  beq s6, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 7\n"
    "  beq s7, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 8\n"
    "  beq s8, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 9\n"
    "  beq s9, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 10\n"
    "  beq s10, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  addi t1, t0, 11\n"
    "  beq s11, t1, 1f\n"
    "  addi a0, a0, 1\n"
    "1:\n"
    "  ld ra, 0(sp)\n"
    "  ld s0, 8(sp)\n"
    "  ld s1, 16(sp)\n"
    "  ld s2, 24(sp)\n"
    "  ld s3, 32(sp)\n"
    "  ld s4, 40(sp)\n"
    "  ld s5, 48(sp)\n"
    "  ld s6, 56(sp)\n"
    "  ld s7, 64(sp)\n"
    "  ld s8, 72(sp)\n"
    "  ld s9, 80(sp)\n"
    "  ld s10, 88(sp)\n"
    "  ld s11, 96(sp)\n"
    "  addi sp, sp, 112\n"
    "  ret\n");

int reg_bad[8];

void
reg_worker(void *arg)
{
  int id = thread_self();
  for (int i = 0; i < 20; i++)
    reg_bad[id] += regcheck(0x1000000000UL * (id + 1) + 0x100 * i);
}

void
test_registers(void)
{
  thread_init();
  for (int i = 1; i <= 7; i++)
    thread_create(reg_worker, 0);
  int bad0 = 0;
  for (int i = 0; i < 20; i++)
    bad0 += regcheck(0xabc000 + i);
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  int bad = bad0;
  for (int i = 1; i <= 7; i++)
    bad += reg_bad[i];
  printf("register mismatches: %d\n", bad);
  check(bad == 0, "s0-s11 survive switches in all 8 threads");
}

// ---------------------------------------------------------------
// thread_switch() on its own: ping-pong between main and a context
// set up by hand, using the layout from the spec (ra, sp, s0-s11).
struct context {
  uint64 ra;
  uint64 sp;
  uint64 s[12];
};

struct context main_ctx, co_ctx;
char co_stack[4096] __attribute__((aligned(16)));
int co_count;

void
co_main(void)
{
  for (;;) {
    co_count++;
    thread_switch(&co_ctx, &main_ctx);
  }
}

void
test_switch_direct(void)
{
  co_ctx.ra = (uint64)co_main;
  co_ctx.sp = (uint64)(co_stack + sizeof(co_stack));
  int good = 1;
  for (int i = 1; i <= 5; i++) {
    thread_switch(&main_ctx, &co_ctx);
    if (co_count != i)
      good = 0;
  }
  check(good, "thread_switch alone: 5 round trips into a hand-made context");
  check(main_ctx.sp != 0 && main_ctx.ra != 0, "thread_switch saved ra and sp into old");
  check(co_ctx.sp > (uint64)co_stack && co_ctx.sp <= (uint64)co_stack + sizeof(co_stack),
        "the other side's saved sp is on its own stack");
}

// ---------------------------------------------------------------
uint64 thread_sp[8];
uint64 main_local_addr;

void
sp_worker(void *arg)
{
  uint64 sp;
  asm volatile("mv %0, sp" : "=r"(sp));
  thread_sp[thread_self()] = sp;
  volatile char big[7500]; // most of an 8192-byte stack
  for (int i = 0; i < sizeof(big); i++)
    big[i] = i;
  thread_yield();
  for (int i = 0; i < sizeof(big); i++)
    if (big[i] != (char)i)
      thread_sp[thread_self()] = 1; // marks corruption
}

void
test_stacks(void)
{
  int local;
  main_local_addr = (uint64)&local;
  thread_init();
  for (int i = 1; i <= 7; i++)
    thread_create(sp_worker, 0);
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  int aligned = 1, apart = 1, notmain = 1;
  for (int i = 1; i <= 7; i++) {
    if (thread_sp[i] % 16 != 0)
      aligned = 0;
    if (thread_sp[i] < main_local_addr + 4096 && thread_sp[i] + 4096 > main_local_addr)
      notmain = 0;
    for (int j = 1; j < i; j++) {
      uint64 d = thread_sp[i] > thread_sp[j] ? thread_sp[i] - thread_sp[j]
                                             : thread_sp[j] - thread_sp[i];
      if (d < 8192)
        apart = 0;
    }
  }
  check(aligned, "every thread's sp is 16-byte aligned (and 7500-byte locals intact)");
  check(apart, "thread stacks are at least 8192 bytes apart");
  check(notmain, "threads do not run on main's stack");
}

// ---------------------------------------------------------------
int nested_order[8];
int nested_n;

void
leaf_fn(void *arg)
{
  nested_order[nested_n++] = thread_self();
}

void
mid_fn(void *arg)
{
  int a = thread_create(leaf_fn, 0);
  int b = thread_create(leaf_fn, 0);
  int ra = thread_join(a);
  int rb = thread_join(b);
  nested_order[nested_n++] = (ra == 0 && rb == 0) ? 10 + thread_self() : -1;
}

void
test_nested(void)
{
  thread_init();
  int m = thread_create(mid_fn, 0); // 1, creates 2 and 3
  check(thread_join(m) == 0, "join a thread that created and joined two others");
  check(nested_n == 3 && nested_order[0] == 2 && nested_order[1] == 3 &&
          nested_order[2] == 11,
        "threads created by a thread run, and are joined by it");
  check(thread_join(2) == -1 && thread_join(3) == -1,
        "already-joined grandchildren: -1");
}

// ---------------------------------------------------------------
void
join0_fn(void *arg)
{
  int r = thread_join(0);
  exit(r == 0 ? 50 : 51);
}

void
child_join0(void)
{
  thread_init();
  thread_create(join0_fn, 0);
  thread_exit(); // thread 0 exits; thread 1 joins it
}

void
exit_from_t1(void *arg)
{
  exit(33);
}

void
child_exit_t1(void)
{
  thread_init();
  thread_create(exit_from_t1, 0);
  thread_create(exit_from_t1, 0);
  thread_yield();
  exit(1); // not reached: thread 1 ends the process first
}

void
child_before_init(void)
{
  // yield and self before thread_init must not crash
  thread_yield();
  exit(thread_self() == 0 ? 60 : 61);
}

// ---------------------------------------------------------------
// Randomized run checked against a model.
// Model state per id: 0 free, 1 alive (runnable/running), 2 exited.
// Whoever gives up the CPU (yield, exit, return) records which id the
// spec says must run next; whoever gets the CPU checks it is that id.
// Joins are only done on ids that do not need to wait, so every
// switch is one the test can see.
int m_state[8];
int expected;
int checking;
int sched_errors, other_errors;
int steps_left;
uint rng = 1;
int n_yield, n_create, n_create_full, n_join, n_join_bad, n_exit, n_return;

uint
rnd(void)
{
  rng = rng * 1103515245 + 12345;
  return (rng >> 16) & 0x7fff;
}

// next alive id after self in id order, wrapping; self if none.
int
model_next(int self)
{
  for (int i = 1; i < 8; i++) {
    int id = (self + i) % 8;
    if (m_state[id] == 1)
      return id;
  }
  return self;
}

void
check_resumed(void)
{
  if (checking && thread_self() != expected) {
    if (sched_errors < 5)
      printf("sched error: expected %d, running %d\n", expected, thread_self());
    sched_errors++;
  }
}

void
do_yield(void)
{
  n_yield++;
  expected = model_next(thread_self());
  thread_yield();
  check_resumed();
}

void worker(void *arg);

void
do_create(void)
{
  int want = -1;
  for (int id = 1; id < 8; id++)
    if (m_state[id] == 0) {
      want = id;
      break;
    }
  int got = thread_create(worker, (void *)(uint64)(1 + rnd() % 40));
  if (got != want)
    other_errors++;
  if (got > 0) {
    m_state[got] = 1;
    n_create++;
  } else {
    n_create_full++;
  }
}

void
do_join(void)
{
  int self = thread_self();
  int id = rnd() % 10 - 1; // -1 .. 8
  int want;
  if (id < 0 || id > 7 || id == self || m_state[id] == 0)
    want = -1;
  else if (m_state[id] == 2)
    want = 0;
  else
    return; // alive: joining would wait; not modelled here
  int got = thread_join(id);
  if (got != want)
    other_errors++;
  if (got == 0) {
    m_state[id] = 0;
    n_join++;
  } else {
    n_join_bad++;
  }
}

void
worker(void *arg)
{
  check_resumed(); // first run of a new thread
  int self = thread_self();
  int n = (int)(uint64)arg;
  volatile int mine[16];
  for (int i = 0; i < 16; i++)
    mine[i] = self * 1000 + i;

  for (int i = 0; i < n && steps_left > 0; i++) {
    steps_left--;
    uint r = rnd() % 100;
    if (r < 55)
      do_yield();
    else if (r < 70)
      do_create();
    else if (r < 85)
      do_join();
    else if (r < 90) {
      n_exit++;
      m_state[self] = 2;
      expected = model_next(self);
      thread_exit();
    }
    for (int k = 0; k < 16; k++)
      if (mine[k] != self * 1000 + k)
        other_errors++;
  }
  n_return++;
  m_state[self] = 2;
  expected = model_next(self);
  // returning from fn: the thread exits
}

void
test_random(void)
{
  thread_init();
  m_state[0] = 1;
  checking = 1;
  steps_left = 20000;
  while (steps_left > 0) {
    steps_left--;
    uint r = rnd() % 100;
    if (r < 50)
      do_yield();
    else if (r < 80)
      do_create();
    else
      do_join();
  }
  // wind down: remaining workers stop at their next step
  checking = 0;
  for (int id = 1; id < 8; id++)
    if (m_state[id] != 0 && thread_join(id) != 0)
      other_errors++;
  int left = 0;
  for (int id = 1; id < 8; id++)
    if (thread_create(worker, 0) != id)
      left++;
  printf("random run: %d yields, %d creates (%d full), %d joins (%d bad-id), %d exits, %d returns\n",
         n_yield, n_create, n_create_full, n_join, n_join_bad, n_exit, n_return);
  check(n_yield > 1000 && n_create > 100 && n_create_full > 10 && n_join > 50 &&
          n_join_bad > 50 && n_exit > 10 && n_return > 10,
        "random run covers yield, create, full table, join, bad join, exit, return");
  check(sched_errors == 0, "every switch went to the next runnable id, as the spec says");
  check(other_errors == 0, "create/join return values and thread stacks match the model");
  check(left == 0, "afterwards all 7 slots are free again");
}

// ---------------------------------------------------------------
// mutex with yields inside the critical section and random yields
struct mutex mtx;
int in_cs, cs_violations, total;

void
mutex_worker(void *arg)
{
  for (int i = 0; i < 200; i++) {
    mutex_lock(&mtx);
    if (in_cs)
      cs_violations++;
    in_cs = 1;
    int t = total;
    int k = rnd() % 3;
    for (int j = 0; j < k; j++)
      thread_yield();
    total = t + 1;
    in_cs = 0;
    mutex_unlock(&mtx);
    if (rnd() % 2)
      thread_yield();
  }
}

void
test_mutex(void)
{
  thread_init();
  for (int i = 1; i <= 7; i++)
    thread_create(mutex_worker, 0);
  mutex_worker(0); // thread 0 competes too
  for (int i = 1; i <= 7; i++)
    thread_join(i);
  printf("mutex total = %d\n", total);
  check(total == 8 * 200 && cs_violations == 0,
        "8 threads x 200 locked increments, no overlap");
  check(mtx.locked == 0, "lock free at the end");
}

// ---------------------------------------------------------------
// calling thread_init() again from thread 0 starts a fresh table
void
noop(void *arg)
{
}

int ran_after;

void
mark(void *arg)
{
  ran_after++;
}

void
spin_forever_t(void *arg)
{
  for (;;) {
    ran_after += 100; // must never run after the re-init
    thread_yield();
  }
}

void
test_reinit(void)
{
  thread_init();
  for (int i = 1; i <= 7; i++)
    thread_create(noop, 0);
  thread_yield(); // all 7 exit, none joined
  check(thread_create(noop, 0) == -1, "table full of exited threads");
  thread_init();
  check(thread_self() == 0, "after re-init, still thread 0");
  check(thread_create(noop, 0) == 1, "after re-init, ids start at 1 again");
  check(thread_join(2) == -1, "after re-init, old threads are gone");
  for (int i = 2; i <= 7; i++)
    thread_create(spin_forever_t, 0); // live, never-ending threads
  thread_init();
  ran_after = 0;
  int t = thread_create(mark, 0);
  thread_yield(); // only the new thread is runnable
  check(t == 1 && ran_after == 1 && thread_join(t) == 0,
        "re-init drops live threads; a new thread runs alone");
}

// ---------------------------------------------------------------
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

  bad += run_child(test_registers) != 0;
  bad += run_child(test_switch_direct) != 0;
  bad += run_child(test_stacks) != 0;
  bad += run_child(test_nested) != 0;
  bad += run_child(test_random) != 0;
  bad += run_child(test_mutex) != 0;
  bad += run_child(test_reinit) != 0;
  check(run_child(child_join0) == 50, "a thread can join thread 0 after it exits");
  check(run_child(child_exit_t1) == 33, "exit() from a non-zero thread ends the process");
  check(run_child(child_before_init) == 60, "yield/self before thread_init are safe");

  if (bad == 0 && failures == 0) {
    printf("uthreadtest2: OK\n");
    exit(0);
  }
  printf("uthreadtest2: FAILED\n");
  exit(1);
}
