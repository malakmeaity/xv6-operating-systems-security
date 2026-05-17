#include "kernel/types.h"
#include "user/user.h"

int main(void) {
  if(audit_read() < 0){
    printf("Access Denied: You do not have permission to read audit logs.\n");
  }
  exit(0);
}
