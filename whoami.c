#include "types.h"
#include "user.h"

int main(void) {
  int id = whoami();
  if(id == 0) printf(1, "Logged in as: ADMIN (UID 0)\n");
  else if(id == 1) printf(1, "Logged in as: PATIENT (UID 1)\n");
  else if(id == 2) printf(1, "Logged in as: DOCTOR (UID 2)\n");
  else printf(1, "Unknown User (UID %d)\n", id);
  exit();
}
