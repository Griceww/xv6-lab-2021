#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char **argv)
{
  if(argc != 2){
    fprintf(2, "usage: sleep int\n");
    exit(1);
  }
  int num = atoi(argv[1]);
  // printf("%d\n", num);
  sleep(num);
  exit(0);
}
