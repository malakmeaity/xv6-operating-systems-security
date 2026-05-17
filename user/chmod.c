#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
  if(argc < 3){
    fprintf(2, "Usage: chmod mode file\n");
    exit(1);
  }
  // Note: For simplicity, we pass the mode as an integer
  if(chmod(argv[2], atoi(argv[1])) < 0)
    fprintf(2, "chmod failed\n");
  exit(0);
}
