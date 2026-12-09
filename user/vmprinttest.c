// vmprinttest - prints vmprint() and vmstat() output for several
// memory layouts, between marker lines, so a host-side script
// (tools/check_vmprint.py, not part of the submission) can check
// every vmprint line and compare vmprint against vmstat.
//
// Output for each scenario:
//   === <name>
//   STAT sz=<n> resident=<n> lazy=<n> ptpages=<n> freepages=<n>
//   <vmprint output>
//   === end
// plus "ADDR <name>=<hex>" lines giving addresses the script expects
// to see mapped.

#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/vmstat.h"
#include "user/user.h"

void
scenario(char *name)
{
  struct vmstat st;

  if (vmstat(&st) != 0) {
    printf("FAIL: vmstat failed in %s\n", name);
    exit(1);
  }
  printf("=== %s\n", name);
  printf("STAT sz=%lu resident=%lu lazy=%lu ptpages=%lu freepages=%lu\n", st.sz,
         st.resident, st.lazy, st.ptpages, st.freepages);
  if (vmprint() != 0) {
    printf("FAIL: vmprint did not return 0\n");
    exit(1);
  }
  printf("=== end\n");
}

int
main(int argc, char *argv[])
{
  scenario("fresh");

  // three lazy pages: nothing new is mapped.
  char *lz = sbrklazy(3 * PGSIZE);
  scenario("lazy3");

  // touch the last of them: exactly one new leaf.
  lz[2 * PGSIZE + 5] = 1;
  printf("ADDR touch=%lx\n", (uint64)(lz + 2 * PGSIZE));
  scenario("touch");

  // 3 MB eagerly: crosses a 2 MB boundary, so it needs another
  // level-0 page-table page.
  char *e = sbrk(3 * 1024 * 1024);
  if (e == SBRK_ERROR) {
    printf("FAIL: sbrk 3MB\n");
    exit(1);
  }
  scenario("eager3m");

  // a page just past 1 GB: needs a new level-1 and level-0 page.
  char *base = sbrk(0);
  uint64 target = (1UL << 30) + 5 * PGSIZE;
  sbrklazy(target + PGSIZE - (uint64)base);
  *(char *)target = 1;
  printf("ADDR far=%lx\n", target);
  scenario("far");

  // shrink back: leaves go away, page-table pages stay.
  sbrk(-(int)((uint64)sbrk(0) - (uint64)lz));
  scenario("shrunk");

  // a forked child has a copy of every mapped page.
  int pid = fork();
  if (pid == 0) {
    scenario("child");
    exit(0);
  }
  wait(0);

  printf("vmprinttest: done\n");
  exit(0);
}
