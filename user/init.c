// init: The initial user-level program

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/spinlock.h"
#include "kernel/sleeplock.h"
#include "kernel/fs.h"
#include "kernel/file.h"
#include "user/user.h"
#include "kernel/fcntl.h"

char *argv[] = { "login", 0 };

int
main(void)
{
  int pid, wpid;
  int fd; // Added for file creation

  if(open("console", O_RDWR) < 0){
    mknod("console", CONSOLE, 0);
    open("console", O_RDWR);
  }
  dup(0);  // stdout
  dup(0);  // stderr

  // 1. Create Directories
  mkdir("patient");
  mkdir("dosage"); 
  mkdir("device");

  // 2. Create the files first (so chown/chmod have something to act on)
  fd = open("patient/records", O_CREATE | O_RDWR);
  close(fd);
  fd = open("dosage/insulin.log", O_CREATE | O_RDWR);
  close(fd);
  fd = open("device/config", O_CREATE | O_RDWR);
  close(fd);

  // 3. Permissions and Ownership
  chown("patient/records", 1, 0);   // Set to Patient UID [cite: 16]
  chmod("patient/records", 0400);  // Read-only [cite: 16]

  chown("dosage/insulin.log", 2, 0); // Set to Doctor UID [cite: 17]
  chmod("dosage/insulin.log", 0600); // Write/Read for Owner [cite: 17]

  chown("device/config", 0, 0);      // Set to Admin UID [cite: 18]
  chmod("device/config", 0600);      // Admin only [cite: 18, 20]

  for(;;){
    printf("init: starting login\n");
    pid = fork();
    if(pid < 0){
      printf("init: fork failed\n");
      exit(1);
    }
    if(pid == 0){
      exec("login", argv);
      printf("init: exec login failed\n"); // Updated message
      exit(1);
    }

    for(;;){
      wpid = wait((int *) 0);
      if(wpid == pid){
        break;
      } else if(wpid < 0){
        printf("init: wait returned an error\n");
        exit(1);
      }
    }
  }
}
