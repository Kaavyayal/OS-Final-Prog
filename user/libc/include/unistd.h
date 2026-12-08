/* Copyright (C) 2026 Ahmed Gheith and contributors.
 *
 * Use restricted to classroom projects.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY
 * SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION
 * OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

#pragma once

#include <stddef.h>

/*
 * System calls, the ones the kernel has (kernel/syscall.h)
 *
 * Like Linux: a failing call returns -1 and sets errno (errno.h).
 */

typedef long ssize_t;

#define SYS_write 1
#define SYS_mmap 9
#define SYS_munmap 11
#define SYS_sched_yield 24
#define SYS_exit 60        // ends the calling thread
#define SYS_exit_group 231 // ends the process, every thread
#define SYS_clone3 435
#define SYS_open 2
#define SYS_close 3
#define SYS_read 0

#define SYS_lseek 8
#define SYS_rt_sigaction 13
#define SYS_nanosleep 35
#define SYS_alarm 37
#define SYS_getpid 39
#define SYS_fork 57
#define SYS_execve 59
#define SYS_wait4 61
#define SYS_kill 62
#define SYS_getcwd 79
#define SYS_chdir 80
#define SYS_getppid 110
#define SYS_reboot 169
#define SYS_gettid 186
#define SYS_futex 202
#define SYS_openat 257
#define SYS_dup3 292
#define SYS_pipe2 293
#define SYS_execveat 322

#ifndef __off_t_defined
#define __off_t_defined
typedef long off_t;
#endif

typedef int pid_t;

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

//open's flags
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2

//start for relative path
#define AT_FDCWD (-100)

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

//wait4 wait status info
#define WIFEXITED(s) (((s) & 0x7f) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WIFSIGNALED(s) (((s) & 0x7f) != 0 && ((s) & 0x7f) != 0x7f)
#define WTERMSIG(s) ((s) & 0x7f)

struct rusage {
  long fields[18];
};

int open(const char *path, int flags, int mode);
int openat(int dirfd, const char *path, int flags, int mode);
off_t lseek(int fd, off_t offset, int whence);
pid_t fork(void);
int execve(const char *path, char *const argv[], char *const envp[]);
int execveat(int dirfd, const char *path, char *const argv[], char *const envp[], int flags);
pid_t wait4(pid_t pid, int *wstatus, int options, struct rusage *usage);
int reboot(int cmd);

pid_t getpid(void);
pid_t getppid(void);
pid_t gettid(void);

long getcwd(char *buf, size_t size);
int chdir(const char *path);
int pipe2(int pipefd[2], int flags);
int dup3(int oldfd, int newfd, int flags);
long futex(unsigned *uaddr, int op, unsigned val, const void *timeout);


// Makes system call n with up to six arguments (pass 0 for the ones it
// doesn't take). Returns its result, or -1 with errno set if it failed.
long syscall(long n, long a0, long a1, long a2, long a3, long a4, long a5);

// The kernel only takes fd 1 and 2 (the console)
ssize_t write(int fd, const void *buf, size_t count);

int sched_yield(void);

// Ends the process (every thread) right away
__attribute__((noreturn)) void _exit(int status);

ssize_t read(int fd, void *buf, size_t count);
int open(const char *path, int flags, int mode);
int close(int fd);
