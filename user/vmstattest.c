// vmstattest - checks the vmstat() system call (A3 Part 1b).
// prints "ok: ..." or "FAIL: ..." per check, then
// "vmstattest: OK" or "vmstattest: FAILED".

#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/vmstat.h"
#include "user/user.h"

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

void
get(struct vmstat *st)
{
  if (vmstat(st) != 0) {
    printf("FAIL: vmstat returned nonzero on a good pointer\n");
    exit(1);
  }
}

// resident + lazy must equal sz / PGSIZE rounded up
int
consistent(struct vmstat *st)
{
  return st->resident + st->lazy == (st->sz + PGSIZE - 1) / PGSIZE;
}

void
show(char *label, struct vmstat *st)
{
  printf("%s: sz=%lu resident=%lu lazy=%lu ptpages=%lu freepages=%lu\n", label,
         st->sz, st->resident, st->lazy, st->ptpages, st->freepages);
}

int
main(int argc, char *argv[])
{
  struct vmstat a, b, c;
  int npages = 10;

  get(&a);
  show("start", &a);
  check(consistent(&a), "resident + lazy == pages in sz at start");
  check(a.sz > 0 && a.resident > 0, "fresh process has resident pages");
  check(a.lazy == 0, "fresh process has no lazy pages");
  check(a.ptpages >= 3, "at least 3 page-table pages (root + 2 levels)");
  check(a.freepages > 0, "some free pages in the system");

  // lazy sbrk: sz grows, nothing gets mapped.
  char *p = sbrklazy(npages * PGSIZE);
  check(p != SBRK_ERROR, "sbrklazy succeeds");
  get(&b);
  show("after sbrklazy", &b);
  check(b.sz == a.sz + npages * PGSIZE, "sz grows by the sbrklazy amount");
  check(b.lazy == a.lazy + npages, "lazy grows by the sbrklazy pages");
  check(b.resident == a.resident, "resident unchanged by sbrklazy");
  check(consistent(&b), "resident + lazy == pages in sz after sbrklazy");

  // touch 4 of the pages: they move from lazy to resident.
  for (int i = 0; i < 4; i++)
    p[i * 2 * PGSIZE] = 1;
  get(&c);
  show("after touching 4", &c);
  check(c.resident == b.resident + 4, "touching 4 lazy pages makes 4 resident");
  check(c.lazy == b.lazy - 4, "and removes 4 lazy pages");
  check(c.freepages < b.freepages, "freepages goes down after faults");
  check(consistent(&c), "resident + lazy == pages in sz after touching");

  // eager sbrk: pages are mapped and free memory goes down.
  get(&a);
  char *q = sbrk(5 * PGSIZE);
  check(q != SBRK_ERROR, "sbrk succeeds");
  get(&b);
  show("after sbrk(5 pages)", &b);
  check(b.resident == a.resident + 5, "eager sbrk adds 5 resident pages");
  check(b.lazy == a.lazy, "eager sbrk adds no lazy pages");
  check(a.freepages - b.freepages >= 5, "freepages drops by at least 5");

  // shrink everything we added.
  sbrk(-(5 + npages) * PGSIZE);
  get(&c);
  show("after shrinking", &c);
  check(consistent(&c), "resident + lazy == pages in sz after shrinking");
  check(c.freepages > b.freepages, "freepages goes back up after shrinking");

  // unaligned size: sz/PGSIZE rounded up.
  sbrklazy(100);
  get(&c);
  check(consistent(&c), "consistent with an unaligned sz");
  sbrk(-100);

  // a big lazy region must not need page-table pages.
  get(&a);
  sbrklazy(1 << 30); // 1 GB
  get(&b);
  show("after 1 GB sbrklazy", &b);
  check(b.lazy == a.lazy + (1 << 30) / PGSIZE, "1 GB lazy region counted");
  check(b.ptpages == a.ptpages, "lazy region adds no page-table pages");
  sbrk(-(1 << 30));

  // bad pointers fail with -1.
  check(vmstat((struct vmstat *)0) == -1, "pointer into read-only text fails");
  check(vmstat((struct vmstat *)0xffffffffffffff00UL) == -1,
        "pointer past MAXVA fails");
  get(&a);
  check(vmstat((struct vmstat *)(a.sz + 2 * PGSIZE)) == -1,
        "pointer above sz fails");

  // the struct may live in a lazy page: copyout faults it in.
  struct vmstat *lz = (struct vmstat *)sbrklazy(PGSIZE);
  check(vmstat(lz) == 0, "vmstat into a lazy page succeeds");
  check(consistent(lz), "and the result is consistent");

  // a child gets a private copy of every mapped page.
  int pid = fork();
  if (pid == 0) {
    struct vmstat k;
    get(&k);
    exit(consistent(&k) ? 0 : 1);
  }
  int xs = -1;
  wait(&xs);
  check(xs == 0, "child's vmstat is consistent");

  if (failures == 0) {
    printf("vmstattest: OK\n");
    exit(0);
  }
  printf("vmstattest: FAILED (%d)\n", failures);
  exit(1);
}
