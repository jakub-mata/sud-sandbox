#ifndef _DISPATCH_H
#define _DISPATCH_H

#include <bits/types/siginfo_t.h>
#include <stdbool.h>
#include <stdio.h>

typedef long SYSCALL_NR;

int sandbox_init(const char* policy_filename);
bool sandbox_filter_syscall(SYSCALL_NR nr);
void sandbox_clean();

#endif
