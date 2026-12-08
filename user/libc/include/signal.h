#pragma once
#include <stddef.h>
#include <unistd.h>

#define SIGINT 2
#define SIGUSR1 10
#define SIGSEGV 11
#define SIGALRM 14
#define SIGTERM 15

#define SA_SIGINFO 0x00000004
#define SA_RESTORER 0x04000000
#define SA_RESTART 0x10000000

typedef unsigned long sigset_t; //sigsetsize is 8

struct sigaction {
    void (*sa_handler)(int);
    unsigned long sa_flags;
    void (*sa_restorer)(void);
    sigset_t sa_mask;
};


int rt_sigaction(int signum, const struct sigaction *act, struct sigaction *oldact, size_t sigsetsize);

int kill(pid_t pid, int sig);

unsigned alarm(unsigned seconds);

//handler's real ret addr
void sa_restorer(void);
