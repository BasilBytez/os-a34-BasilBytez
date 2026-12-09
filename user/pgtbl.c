// pgtbl - print this process's page table with the vmprint() system call.

#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if (vmprint() < 0) {
    fprintf(2, "pgtbl: vmprint failed\n");
    exit(1);
  }
  exit(0);
}
