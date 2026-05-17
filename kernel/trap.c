#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
char*
trapname(int trapno) {
  switch(trapno) {
    case 1:  return "Instruction Access Fault";
    case 2:  return "Illegal Instruction";
    case 3:  return "Breakpoint";
    case 5:  return "Load Access Fault";
    case 7:  return "Store Access Fault";
    case 8:  return "Environment Call (Syscall)"; // This is the main one
    case 12: return "Instruction Page Fault";
    case 13: return "Load Page Fault";
    case 15: return "Store Page Fault";
    default: return "Unknown Trap";
  }
}


#define AUDIT_BUF_SIZE 10

struct audit_entry {
  int pid;
  int uid;
  uint64 tick;
};

struct {
  struct audit_entry entries[AUDIT_BUF_SIZE];
  int head; // Where the next log goes
} audit_ring;


struct spinlock tickslock;
uint ticks;

extern char trampoline[], uservec[];

// in kernelvec.S, calls kerneltrap().
void kernelvec();

extern int devintr();

void
trapinit(void)
{
  initlock(&tickslock, "time");
}

// set up to take exceptions and traps while in the kernel.
void
trapinithart(void)
{
  w_stvec((uint64)kernelvec);
}

//
// handle an interrupt, exception, or system call from user space.
// called from, and returns to, trampoline.S
// return value is user satp for trampoline.S to switch to.
//
uint64
usertrap(void)
{
  int which_dev = 0;

  if((r_sstatus() & SSTATUS_SPP) != 0)
    panic("usertrap: not from user mode");

  // send interrupts and exceptions to kerneltrap(),
  // since we're now in the kernel.
  w_stvec((uint64)kernelvec);

  struct proc *p = myproc();
  
  // save user program counter.
  p->trapframe->epc = r_sepc();
  
if(r_scause() == 8){
    // --- FINAL STABLE AUDIT LOG ---
    // 1. Only processes that aren't init/sh (PID > 2)
    // 2. ONLY audit the 'exec' syscall (Syscall #7) to prevent loops
    if(p->pid > 2 && p->trapframe->a7 == 7) {
       printf("\n[AUDIT] PID: %d | UID: %d | Trap: %s | EIP: 0x%lx\n", 
              p->pid, p->uid, trapname(r_scause()), p->trapframe->epc);

// 'ticks' is a global kernel variable for time
       extern uint ticks; 
       audit_log(p->pid, p->uid, ticks);
    }
    // --- END AUDIT LOG ---

    if(p->killed)
      kexit(-1);

    p->trapframe->epc += 4;
    intr_on();
    syscall();
  }
   else if((which_dev = devintr()) != 0){
    // ok
  } else if((r_scause() == 15 || r_scause() == 13) &&
            vmfault(p->pagetable, r_stval(), (r_scause() == 13)? 1 : 0) != 0) {
    // page fault on lazily-allocated page
  } else {
    printf("usertrap(): unexpected scause 0x%lx pid=%d\n", r_scause(), p->pid);
    printf("            sepc=0x%lx stval=0x%lx\n", r_sepc(), r_stval());
    setkilled(p);
  }

  if(killed(p))
    kexit(-1);

  // give up the CPU if this is a timer interrupt.
  if(which_dev == 2)
    yield();

  prepare_return();

  // the user page table to switch to, for trampoline.S
  uint64 satp = MAKE_SATP(p->pagetable);

  // return to trampoline.S; satp value in a0.
  return satp;
}
void
prepare_return(void)
{
  struct proc *p = myproc();

  // we're about to switch the destination of traps from
  // kerneltrap() to usertrap(). because a trap from kernel
  // code to usertrap would be a disaster, turn off interrupts.
  intr_off();

  // send syscalls, interrupts, and exceptions to uservec in trampoline.S
  uint64 trampoline_uservec = TRAMPOLINE + (uservec - trampoline);
  w_stvec(trampoline_uservec);

  // set up trapframe values that uservec will need when
  // the process next traps into the kernel.
  p->trapframe->kernel_satp = r_satp();         // kernel page table
  p->trapframe->kernel_sp = p->kstack + PGSIZE; // process's kernel stack
  p->trapframe->kernel_trap = (uint64)usertrap;
  p->trapframe->kernel_hartid = r_tp();         // hartid for cpuid()

  // set up the registers that trampoline.S's sret will use
  // to get to user space.
  
  // set S Previous Privilege mode to User.
  unsigned long x = r_sstatus();
  x &= ~SSTATUS_SPP; // clear SPP to 0 for user mode
  x |= SSTATUS_SPIE; // enable interrupts in user mode
  w_sstatus(x);

  // set S Exception Program Counter to the saved user pc.
  w_sepc(p->trapframe->epc);
}

// interrupts and exceptions from kernel code go here via kernelvec,
// on whatever the current kernel stack is.
void 
kerneltrap()
{
  int which_dev = 0;
  uint64 sepc = r_sepc();
  uint64 sstatus = r_sstatus();
  uint64 scause = r_scause();
  
  if((sstatus & SSTATUS_SPP) == 0)
    panic("kerneltrap: not from supervisor mode");
  if(intr_get() != 0)
    panic("kerneltrap: interrupts enabled");

  if((which_dev = devintr()) == 0){
    // interrupt or trap from an unknown source
    printf("scause=0x%lx sepc=0x%lx stval=0x%lx\n", scause, r_sepc(), r_stval());
    panic("kerneltrap");
  }

  // give up the CPU if this is a timer interrupt.
  if(which_dev == 2 && myproc() != 0)
    yield();

  // the yield() may have caused some traps to occur,
  // so restore trap registers for use by kernelvec.S's sepc instruction.
  w_sepc(sepc);
  w_sstatus(sstatus);
}

void
clockintr()
{
  if(cpuid() == 0){
    acquire(&tickslock);
    ticks++;
    wakeup(&ticks);
    release(&tickslock);
  }

  // ask for the next timer interrupt. this also clears
  // the interrupt request. 1000000 is about a tenth
  // of a second.
  w_stimecmp(r_time() + 1000000);
}

// check if it's an external interrupt or software interrupt,
// and handle it.
// returns 2 if timer interrupt,
// 1 if other device,
// 0 if not recognized.
int
devintr()
{
  uint64 scause = r_scause();

  if(scause == 0x8000000000000009L){
    // this is a supervisor external interrupt, via PLIC.

    // irq indicates which device interrupted.
    int irq = plic_claim();

    if(irq == UART0_IRQ){
      uartintr();
    } else if(irq == VIRTIO0_IRQ){
      virtio_disk_intr();
    } else if(irq){
      printf("unexpected interrupt irq=%d\n", irq);
    }

    // the PLIC allows each device to raise at most one
    // interrupt at a time; tell the PLIC the device is
    // now allowed to interrupt again.
    if(irq)
      plic_complete(irq);

    return 1;
  } else if(scause == 0x8000000000000005L){
    // timer interrupt.
    clockintr();
    return 2;
  } else {
    return 0;
  }
}


void
audit_log(int pid, int uid, uint64 tick)
{

// 1. Save the current head index to show which slot we are filling
  int current_slot = audit_ring.head;

  //2. Insert into the current head position
  audit_ring.entries[audit_ring.head].pid = pid;
  audit_ring.entries[audit_ring.head].uid = uid;
  audit_ring.entries[audit_ring.head].tick = tick;

  //3. Move the head forward, wrap around to 0 if we hit AUDIT_BUF_SIZE
  audit_ring.head = (audit_ring.head + 1) % AUDIT_BUF_SIZE;

// 4. Verification Print for Phase 3.2
  printf("  [RING BUFFER] Saved to slot: %d | Next write will be at: %d | Time: %d ticks\n", 
         current_slot, audit_ring.head, (int)tick);
}


// --- REQUIREMENT 3.3: ROOT-ONLY AUDIT READER ---
uint64
sys_audit_read(void)
{
  struct proc *p = myproc();

  // 1. Check if the user is Admin (UID 0)
  if(p->uid != 0){
    printf("\n[SECURITY ALERT] Unauthorized access attempt to Audit Logs by UID: %d (PID: %d)\n", p->uid, p->pid);
    return -1; // Standard EPERM (Error: Permission Denied)
  }

  // 2. If Admin, print the buffer contents
  printf("\n--- SECURE AUDIT LOG DUMP (ADMIN ONLY) ---\n");
  printf("SLOT       PID        UID        TICKS\n");
  
  for(int i = 0; i < AUDIT_BUF_SIZE; i++){
    // Only print slots that have actually been used
    if(audit_ring.entries[i].pid != 0){
      printf("[%d]        %d          %d          %d\n",
             i, 
             audit_ring.entries[i].pid, 
             audit_ring.entries[i].uid, 
             (int)audit_ring.entries[i].tick);
    }
  }
  printf("--- END OF DUMP ---\n");

  return 0;
}
