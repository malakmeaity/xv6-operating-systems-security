struct user {
  char username[16];
  char password_hash[32]; // Passwords MUST be hashed
  int uid;
  int gid;
};
