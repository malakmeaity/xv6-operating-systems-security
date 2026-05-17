#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
  if(argc < 5){
    printf("Usage: useradd username password uid gid\n");
    exit(1);
  }

  // Passing 4 arguments: name, pass, uid, gid
  if(useradd(argv[1], argv[2], atoi(argv[3]), atoi(argv[4])) < 0){
    printf("useradd failed\n");
    exit(1);
  }
  exit(0);
}
