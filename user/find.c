#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

char*
fmtname(char *path)
{
  static char buf[DIRSIZ+1];
  char *p;

  // Find first character after last slash.
  for(p=path+strlen(path); p >= path && *p != '/'; p--)
    ;
  p++;

  // Return blank-padded name.
  if(strlen(p) >= DIRSIZ)
    return p;
  memmove(buf, p, strlen(p));
  return buf;
}

void
find(char *real_path, char *file_name)
{
  char buf[512], *p;
  int fd;
  struct dirent de;
  struct stat st;

  if((fd = open(real_path, 0)) < 0){
    fprintf(2, "cannot open %s\n", real_path);
    return;
  }

  if(fstat(fd, &st) < 0){
    fprintf(2, "cannot stat %s\n", real_path);
    close(fd);
    return;
  }
  // printf("fd %d\n", fd);
  switch(st.type){
  case T_FILE:
    if (strcmp(fmtname(real_path), file_name) == 0) {
      printf("%s\n", real_path);
    }
    break;

  case T_DIR:
    if(strlen(real_path) + 1 + DIRSIZ + 1 > sizeof buf){
      printf("ls: path too long\n");
      break;
    }
    strcpy(buf, real_path);
    p = buf+strlen(buf);
    *p++ = '/';
    while(read(fd, &de, sizeof(de)) == sizeof(de)){
      if(de.inum == 0)
        continue;
      if (strcmp(de.name, ".") == 0 ||
          strcmp(de.name, "..") == 0) {
        continue;
      }
      if (fork() == 0) {
        close(fd);
        memmove(p, de.name, DIRSIZ);
        p[DIRSIZ] = 0;
        find(buf, file_name);
        exit(0);
      } else {
        wait(0);
      }
    }
    break;
  }
  close(fd);
}

int
main(int argc, char *argv[])
{
  if(argc < 3){
    fprintf(2, "find [path] [file name]");
    exit(1);
  }
  find(argv[1], argv[2]);
  exit(0);
}
