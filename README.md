# Operating Systems Security Project

Arab Academy for Science, Technology and Maritime Transport  
College of Computing and Information Technology

Course: Operating Systems Security - CCY4304  
Semester: Spring 2026  
Lecturer: Prof. Dr. Ayman Adel  
TAs: Abdelrahman Solyman  

## Project Description

This project extends xv6 with kernel-level security features:

- Role-based user authentication
- UNIX-style file permissions
- System call audit logging

## Implemented Features

### Phase 1 - User Authentication
- Added user roles: admin, patient, doctor
- Added user management system calls
- Added password functionality
- Enforced login before shell access

### Phase 2 - File Access Control
- Added file ownership and permissions
- Added chmod/chown support
- Enforced access control in file operations

### Phase 3 - Syscall Audit Log
- Added syscall logging
- Added audit buffer
- Restricted audit reading to admin users
