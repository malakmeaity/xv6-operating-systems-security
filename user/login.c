#include "kernel/types.h"
#include "user/user.h"

int main() {
  char user[16], pass[64];

  while(1) { // Infinite loop: force login until success
    printf("\n--- XV6 SECURE GATEWAY ---\n");
    printf("Username: ");
    gets(user, 16);
    for(int i = 0; i < 16; i++) { if(user[i] == '\n') user[i] = 0; }

    printf("Password: ");
    gets(pass, 64);
    for(int i = 0; i < 64; i++) { if(pass[i] == '\n') pass[i] = 0; }

    if(login(user, pass) == 0) {
      printf("Access Granted. Welcome, %s.\n\n", user);
      char *args[] = { "sh", 0 };
      exec("sh", args); // Launch shell with the logged-in UID
      printf("Login error: exec sh failed\n");
    } else {
      printf("Access Denied. Invalid credentials.\n");
    }
  }
  exit(0);
}
