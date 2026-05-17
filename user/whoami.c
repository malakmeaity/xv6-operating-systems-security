#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  // 1. Ask the kernel for the current process UID
  int uid = getuid(); 

  // 2. Map that UID to the specific roles required for your project
  if(uid == 0) {
    printf("Logged in as: ADMIN (UID 0)\n");
  } 
  else if(uid == 1) {
    printf("Logged in as: PATIENT (UID 1)\n");
  } 
  else if(uid == 2) {
    printf("Logged in as: DOCTOR (UID 2)\n");
  } 
  else {
    printf("Unknown User (UID %d)\n", uid);
  }

  exit(0);
}
