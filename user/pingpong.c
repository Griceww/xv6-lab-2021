#include "kernel/types.h"
#include "user.h"

int main() {
  int p[2];
  if (pipe(p) < 0) {
    fprintf(2, "pipe fail");
  }
  if (fork() == 0) {
    char c;
    close(p[1]);
    read(p[0], &c, 1);
    if (c != '1') {
      fprintf(2, "assert fail");
    }
    close(p[0]);
    printf("%d: received ping\n", getpid());
    exit(0);
  } else {
    close(p[0]);
    write(p[1], "1", 1);
    close(p[1]);
    wait(0);
    printf("%d: received pong\n", getpid());
    exit(0);
  }
}