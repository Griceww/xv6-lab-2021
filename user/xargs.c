#include "kernel/types.h"
#include "user.h"
#include "stdbool.h"

#define MAXARGS 10

char *new_argv[MAXARGS];

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(2, "argv is too small");
    exit(1);
  }
  int n = 10;
  if (strcmp(argv[1], "-n") == 0) {
    if (argc < 4) {
      fprintf(2, "argv is too small");
      exit(1);
    }
    n = atoi(argv[2]);
    for (int i = 0; i + 3 < argc; ++i) {
      new_argv[i] = argv[i + 3];
    }
    argc -= 3;
  } else {
    for (int i = 0; i + 1 < argc; ++i) {
      new_argv[i]= argv[i + 1];
    }
    --argc;
  }
  // printf("%d:\n", argc);
  // for (int i = 0; i < argc; ++i) {
  //   printf("%s\n", argv[i]);
  // }
  // printf("%d\n", argc);
  static char buf[512], *begin, *end;
  memset(buf, 0, sizeof(buf));
  begin = end = buf;
  int add_argc = 0;
  bool runed = false;
  while (read(0, end, 1) != 0) {
    if (end[0] == ' ' || end[0] == '\n' || end[0] == '\r') {
      *end = '\0';
      int len = strlen(begin);
      if (len == 0) {
        continue;
      }
      // printf("%s %d\n", begin, len);
      new_argv[argc + add_argc] = begin;
      begin += len + 1;
      ++end;
      ++add_argc;
      if (add_argc == n) {
        new_argv[argc + add_argc] = 0;
        if (fork() == 0) {
          // printf("#\n");
          exec(new_argv[0], new_argv);
          // printf("#\n");
          exit(0);
        }
        wait(0);
        add_argc = 0;
        runed = true;
      }
    } else {
      // printf("%c(%d)\n", end[0], argc);
      ++end;
    }
  }
  int len = strlen(begin);
  if (len) {
    // printf("begin %s\n", begin);
    *end = '\0';
    new_argv[argc + add_argc] = begin;
    ++add_argc;
  }
  if (add_argc || !runed) {
    new_argv[argc + add_argc] = 0;
    if (fork() == 0) {
      // printf("# %d\n", argc + add_argc);
      exec(new_argv[0], new_argv);
      exit(0);
    }
    wait(0);
  }
  exit(0);
}