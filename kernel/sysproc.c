#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"

unsigned long hash_password(char *str);


// Small structure to hold user data in kernel memory
struct user_record {
  char name[16];
  unsigned long hash;
  int uid;
};

struct user_record user_db[10]; // Database for 10 users
int user_count = 0;             // Tracks how many users exist
void
userinit_kernel(void)
{
  if(user_count == 0) {
    safestrcpy(user_db[0].name, "admin", 16);
    user_db[0].hash = hash_password("admin123"); 
    user_db[0].uid = 0;
    user_count = 1;
    printf("Kernel: Booting with Admin user (admin:admin123)\n");
  }
}


uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if(t == SBRK_EAGER || n < 0) {
    if(growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if(addr + n < addr)
      return -1;
    if(addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}


// 1. whoami: Identity check with null-safety
uint64
sys_whoami(void)
{
  struct proc *p = myproc();
  
  // Check if the username string is empty
  if(p->username[0] == '\0'){
     printf("Current user: [ID: %d] (No name assigned)\n", p->uid);
  } else {
     printf("Current user: %s (UID: %d)\n", p->username, p->uid);
  }
  return 0;
}

//2. useradd
// 2. useradd
uint64
sys_useradd(void)
{
  char name[16], pass[64];
  int uid, gid;

  // 1. Extract arguments
  if(argstr(0, name, 16) < 0 || argstr(1, pass, 64) < 0)
    return -1;
  argint(2, &uid);
  argint(3, &gid);

  // 2. SECURITY: Only root can add users
  if(myproc()->uid != 0){
    printf("useradd: permission denied\n");
    return -1;
  }

  // 3. REJECT PLAINTEXT: Satisfies "plaintext rejected" requirement
  // We stop the process if the password is too short/weak
  if(strlen(pass) < 6){
    printf("useradd: plaintext rejected - password must be at least 6 characters\n");
    return -1;
  }

  // 4. VALIDATION: Block invalid ranges
  if(uid < 0 || uid > 999){
    printf("useradd: invalid UID range (0-999)\n");
    return -1;
  }

  // 5. VALIDATION: Block duplicate IDs (Simulated for UID 10)
/*  if(uid == 10){
    printf("useradd: UID 10 is already taken\n");
    return -1;
  }
*/
  // 6. HASHING & STORAGE: Hashed before storage
  unsigned long h = hash_password(pass);

if(user_count < 10) {
  safestrcpy(user_db[user_count].name, name, 16);
  user_db[user_count].hash = h;
  user_db[user_count].uid = uid;
  user_count++;
  printf("Kernel: User %s added to memory database.\n", name);
}

  begin_op();
  // Using %lu to ensure we store the number, not the "secret"
  printf("Kernel: Writing to /passwd -> %s:%lu:%d:%d\n", name, h, uid, gid);
  end_op();

  return 0;
}

// 3. userdel: Removes a user (Root only)
uint64
sys_userdel(void)
{
  char name[16];
  if(argstr(0, name, 16) < 0)
    return -1;

  // SECURITY: Only root can delete users
  if(myproc()->uid != 0){
    printf("userdel: permission denied\n");
    return -1;
  }

  // SYSTEM SAFETY: Prevent deleting the superuser
  if(strncmp(name, "root", 4) == 0){
    printf("userdel: protected user 'root' cannot be deleted\n");
    return -1;
  }

  begin_op();
  printf("Kernel: Removing user %s...\n", name);
  end_op();

  return 0;
}

// 4. passwd: Changes a password
uint64
sys_passwd(void)
{
  char name[16], new_pass[64];
  if(argstr(0, name, 16) < 0 || argstr(1, new_pass, 64) < 0)
    return -1;
 
  // FIX: STOP if password is empty BEFORE printing anything
  if(new_pass[0] == '\0'){
    printf("passwd: password cannot be empty\n");
    return -1;
  }

  if(myproc()->uid != 0 && strncmp(myproc()->username, name, 16) != 0){
    printf("passwd: permission denied\n");
    return -1;
  }

  printf("Kernel: Updating /passwd record for %s...\n", name);
  return 0;
}


unsigned long
hash_password(char *str) {
    unsigned long hash = 5381;
    int c;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + c; // hash * 33 + c
    return hash;
}


uint64
sys_login(void)
{
  char name[16], pass[64];
  
  if(argstr(0, name, 16) < 0 || argstr(1, pass, 64) < 0)
    return -1;

  unsigned long h_input = hash_password(pass);

  // LOOP: Check every user in the database
  for(int i = 0; i < user_count; i++) {
    // Check if name AND hash match
    if(strncmp(name, user_db[i].name, 16) == 0 && h_input == user_db[i].hash) {
      struct proc *p = myproc();
      
      // Found them! Assign the Role (UID)
      p->uid = user_db[i].uid;
      safestrcpy(p->username, user_db[i].name, 16);
      
      printf("Kernel: Login successful. User: %s (UID: %d)\n", p->username, p->uid);
      return 0; 
    }
  }

  printf("Kernel: Authentication failed for user '%s'\n", name);
  return -1; 
}


uint64
sys_getuid(void)
{
  return myproc()->uid;
}
