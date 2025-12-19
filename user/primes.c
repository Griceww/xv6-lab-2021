#include "kernel/types.h"
#include "user.h"
#include "stdbool.h"
void Solve(int *p) {
  int prime;
  read(p[0], &prime, sizeof(prime));
  printf("prime %d\n", prime);
  if (prime == 31) {
    close(p[0]);
    exit(0);
  }
  int p_next[2];
  pipe(p_next);
  if (fork() == 0) {
    close(p_next[1]);
    Solve(p_next);
  } else {
    close(p_next[0]);
    int i;
    while (read(p[0], &i, sizeof(i)) != 0) {
      if (i % prime != 0) {
        write(p_next[1], &i, sizeof(i));
      }
    }
    close(p[0]);
    close(p_next[1]);
    wait(0);
    exit(0);
  }
}
int main() {
  int p[2];
  pipe(p);
  if (fork() == 0) {
    close(p[1]);
    Solve(p);
  } else {
    close(p[0]);
    for (int i = 2; i < 36; ++i) {
      write(p[1], &i, sizeof(i));
    }
    close(p[1]);
    wait(0);
    exit(0);
  }
  return 0;
}