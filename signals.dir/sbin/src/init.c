/* Linux x86-64 syscall ABI; no libc or dynamic loader required. */
static long syscall6(long n, long a, long b, long c, long d, long e, long f) {
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    register long r9 __asm__("r9") = f;
    long result;
    __asm__ volatile("syscall" : "=a"(result)
        : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8), "r"(r9)
        : "rcx", "r11", "memory");
    return result;
}
static void say(const char *s) {
    long len = 0;
    while (s[len]) ++len;
    syscall6(1, 1, (long)s, len, 0, 0, 0);
}
static void finish(long status) {
    syscall6(60, status, 0, 0, 0, 0, 0);
    for (;;) {}
}
static void check(int condition, const char *message) {
    if (!condition) {
        say("*** FAIL: ");
        say(message);
        say("\n");
        finish(1);
    }
}

static void wait_signal(long child, int sig) {
    int status = 0;
    check(syscall6(61, child, (long)&status, 0, 0, 0, 0) == child,
          "wait4 did not return the child PID");
    check((status & 0x7f) == sig, "wrong terminating signal");
}

static void test_default_action(int sig) {
    long child = syscall6(57, 0, 0, 0, 0, 0, 0);  /* fork */
    check(child >= 0, "fork");

    if (child == 0) {
        long self = syscall6(39, 0, 0, 0, 0, 0, 0);  /* getpid */
        check(syscall6(62, self, sig, 0, 0, 0, 0) == 0, "kill syscall");
        check(0, "child survived the default action");
    }

    wait_signal(child, sig);
}

struct kernel_action {
    unsigned long handler, flags, restorer, mask;
};

extern void signal_restorer(void);
__asm__(".global signal_restorer\nsignal_restorer:\n"
        "mov $15, %eax\nsyscall\nud2\n");

static volatile int handled_signal;

static void remember_signal(int sig) {
    handled_signal = sig;
}

static void test_handler(void) {
    struct kernel_action action = {
        (unsigned long)remember_signal,
        0x04000000UL,  /* SA_RESTORER */
        (unsigned long)signal_restorer,
        0
    };

    check(syscall6(13, 12, (long)&action, 0, 8, 0, 0) == 0,
          "install SIGUSR2 handler");

    struct kernel_action previous = {0};
    check(syscall6(13, 12, 0, (long)&previous, 8, 0, 0) == 0,
          "query SIGUSR2 action");
    check(previous.handler == action.handler && previous.flags == action.flags &&
          previous.restorer == action.restorer && previous.mask == action.mask,
          "wrong previous SIGUSR2 action");

    struct kernel_action ignore = {.handler = 1};
    check(syscall6(13, 12, (long)&ignore, 1, 8, 0, 0) == -14,
          "bad previous-action pointer should return EFAULT");

    long self = syscall6(39, 0, 0, 0, 0, 0, 0);
    check(syscall6(62, self, 12, 0, 0, 0, 0) == 0, "send SIGUSR2");
    check(handled_signal == 12, "handler did not run and return");

    struct kernel_action default_action = {0};
    check(syscall6(13, 12, (long)&default_action, 0, 8, 0, 0) == 0,
          "reset SIGUSR2 disposition");

    say("*** SIGUSR2 handler ran and returned\n");
}

static void test_sigkill(void) {
    struct kernel_action ignore = {.handler = 1};
    check(syscall6(13, 9, (long)&ignore, 0, 8, 0, 0) == -22,
          "rt_sigaction should reject SIGKILL");

    long child = syscall6(57, 0, 0, 0, 0, 0, 0);
    check(child >= 0, "fork SIGKILL child");
    if (child == 0) {
        for (;;)
            syscall6(24, 0, 0, 0, 0, 0, 0);  /* sched_yield */
    }

    check(syscall6(62, child, 9, 0, 0, 0, 0) == 0, "send SIGKILL");
    wait_signal(child, 9);
    say("*** SIGKILL passed\n");
}

static long fork_child(void) {
    long child = syscall6(57, 0, 0, 0, 0, 0, 0);
    check(child >= 0, "fork signal test child");
    return child;
}

static void yield_cpu(void) {
    syscall6(24, 0, 0, 0, 0, 0, 0);
}

static void test_alarm(void) {
    long child = fork_child();
    if (child == 0) {
        check(syscall6(37, 1, 0, 0, 0, 0, 0) == 0, "arm alarm");
        for (;;)
            yield_cpu();
    }
    wait_signal(child, 14);
}

// These instructions exercise the CPU's exception entry instead of kill().
static void test_fault(int sig) {
    long child = fork_child();
    if (child == 0) {
        switch (sig) {
        case 4: __asm__ volatile("ud2"); break;
        case 5: __asm__ volatile("int3"); break;
        case 8:
            __asm__ volatile("xor %%edx, %%edx\n\t"
                             "mov $1, %%eax\n\t"
                             "xor %%ecx, %%ecx\n\t"
                             "div %%ecx" ::: "rax", "rcx", "rdx", "cc");
            break;
        case 11:
            __asm__ volatile("movb (%%rax), %%al" : : "a"(0UL) : "memory");
            break;
        }
        check(0, "child survived the CPU fault");
    }
    wait_signal(child, sig);
}

static void test_sigbus(int flags) {
    long child = fork_child();
    if (child == 0) {
        long fd = syscall6(2, (long)"/sbin/init", 0, 0, 0, 0, 0);
        check(fd >= 0, "open test executable");
        // Map a page well past the end of this small file.
        long addr = syscall6(9, 0, 4096, 1, flags, fd, 1024 * 1024);
        check(addr > 0, "map test executable");
        __asm__ volatile("movb (%%rax), %%al" : : "a"(addr) : "memory");
        check(0, "child survived read beyond file EOF");
    }
    wait_signal(child, 7);
}

static void set_action(int sig, const struct kernel_action *action) {
    check(syscall6(13, sig, (long)action, 0, 8, 0, 0) == 0, "set signal action");
}

static const struct kernel_action remember_action = {
    (unsigned long)remember_signal,
    0x04000000UL,  /* SA_RESTORER */
    (unsigned long)signal_restorer,
    0
};
static const struct kernel_action default_action = {0};
static const struct kernel_action ignore_action = {.handler = 1};

static void test_ignored_default(int sig) {
    long self = syscall6(39, 0, 0, 0, 0, 0, 0);
    check(syscall6(62, self, sig, 0, 0, 0, 0) == 0, "send default ignored signal");
    handled_signal = 0;
    set_action(sig, &remember_action);
    check(syscall6(62, self, sig, 0, 0, 0, 0) == 0, "send handled signal");
    check(handled_signal == sig, "handler did not receive signal");
    set_action(sig, &default_action);
}

static void test_sigxcpu(void) {
    test_default_action(24);
    long self = syscall6(39, 0, 0, 0, 0, 0, 0);
    handled_signal = 0;
    set_action(24, &ignore_action);
    check(syscall6(62, self, 24, 0, 0, 0, 0) == 0, "send ignored SIGXCPU");
    set_action(24, &remember_action);
    check(handled_signal == 0, "ignored SIGXCPU remained pending");
    check(syscall6(62, self, 24, 0, 0, 0, 0) == 0, "send caught SIGXCPU");
    check(handled_signal == 24, "SIGXCPU handler did not run and return");
    set_action(24, &default_action);
}

static long write_to_broken_pipe(void) {
    int fd[2];
    const char byte = 'x';
    check(syscall6(293, (long)fd, 0, 0, 0, 0, 0) == 0, "pipe2");
    check(syscall6(3, fd[0], 0, 0, 0, 0, 0) == 0, "close read end");
    long result = syscall6(1, fd[1], (long)&byte, 1, 0, 0, 0);
    check(syscall6(3, fd[1], 0, 0, 0, 0, 0) == 0, "close write end");
    return result;
}

static void test_sigpipe(void) {
    // Create the pipe inside the child so the parent has no copy of the read end.
    long child = fork_child();
    if (child == 0) {
        write_to_broken_pipe();
        check(0, "child survived default SIGPIPE");
    }
    wait_signal(child, 13);

    const struct kernel_action ignore = {.handler = 1};
    set_action(13, &ignore);
    check(write_to_broken_pipe() == -32, "broken pipe did not return EPIPE");
    set_action(13, &default_action);
}

static void test_stopped_pipe_reader(const struct kernel_action *continue_action,
                                     int expected_signal) {
    int ready_pipe[2], data_pipe[2];
    const char byte = 'x';
    check(syscall6(293, (long)ready_pipe, 0, 0, 0, 0, 0) == 0, "reader setup pipe");
    check(syscall6(293, (long)data_pipe, 0, 0, 0, 0, 0) == 0, "reader data pipe");
    long child = fork_child();
    if (child == 0) {
        handled_signal = 0;
        set_action(18, continue_action);
        /* Let the parent stop us after the action is set. */
        check(syscall6(1, ready_pipe[1], (long)&byte, 1, 0, 0, 0) == 1, "reader ready");
        char received = 0;
        check(syscall6(0, data_pipe[0], (long)&received, 1, 0, 0, 0) == 1 &&
              received == 'x', "stop test read");
        check(handled_signal == expected_signal, "wrong SIGCONT handler behavior");
        finish(42);
    }
    char ready = 0;
    check(syscall6(0, ready_pipe[0], (long)&ready, 1, 0, 0, 0) == 1 && ready == byte,
          "wait for reader setup");
    check(syscall6(62, child, 19, 0, 0, 0, 0) == 0, "send SIGSTOP");
    check(syscall6(1, data_pipe[1], (long)&byte, 1, 0, 0, 0) == 1, "wake stopped reader");
    /* Let the reader run if the pipe wakeup put it back on the ready queue. */
    for (unsigned i = 0; i < 64; ++i)
        yield_cpu();
    int status = 0;
    check(syscall6(61, child, (long)&status, 1, 0, 0, 0) == 0,
          "stopped child ran after pipe became readable");
    check(syscall6(62, child, 18, 0, 0, 0, 0) == 0, "send SIGCONT");
    check(syscall6(61, child, (long)&status, 0, 0, 0, 0) == child &&
          status == (42 << 8), "continued child did not finish");
    for (unsigned i = 0; i < 2; ++i) {
        check(syscall6(3, ready_pipe[i], 0, 0, 0, 0, 0) == 0, "close setup pipe");
        check(syscall6(3, data_pipe[i], 0, 0, 0, 0, 0) == 0, "close data pipe");
    }
}

static void test_stop_continue(void) {
    check(syscall6(13, 19, (long)&remember_action, 0, 8, 0, 0) == -22,
          "rt_sigaction should reject SIGSTOP");
    test_stopped_pipe_reader(&default_action, 0);
    test_stopped_pipe_reader(&ignore_action, 0);
    test_stopped_pipe_reader(&remember_action, 18);

    long child = fork_child();
    if (child == 0) {
        long self = syscall6(39, 0, 0, 0, 0, 0, 0);
        check(syscall6(62, self, 19, 0, 0, 0, 0) == 0, "stop self");
        check(0, "child ran after stopping itself");
    }
    for (unsigned i = 0; i < 64; ++i)
        yield_cpu();
    check(syscall6(62, child, 9, 0, 0, 0, 0) == 0, "kill stopped child");
    wait_signal(child, 9);
}

static void test_sigchld(void) {
    handled_signal = 0;
    set_action(17, &remember_action);
    long child = fork_child();
    if (child == 0)
        finish(42);

    int status = 0;
    check(syscall6(61, child, (long)&status, 0, 0, 0, 0) == child, "wait SIGCHLD child");
    check(status == (42 << 8), "wrong SIGCHLD child exit status");
    // wait4 can see the exit result before another core posts the notification.
    for (unsigned i = 0; i < 10000 && handled_signal == 0; ++i)
        yield_cpu();
    check(handled_signal == 17, "missing child-exit notification");
    set_action(17, &default_action);
}

static void test_breakpoint_handler(void) {
    handled_signal = 0;
    set_action(5, &remember_action);
    __asm__ volatile("int3");
    check(handled_signal == 5, "breakpoint handler did not return");
    set_action(5, &default_action);
}

void test_main(void) {
    test_default_action(12);
    say("*** SIGUSR2 default action passed\n");

    test_default_action(1);
    test_default_action(3);
    test_default_action(6);
    say("*** SIGHUP, SIGQUIT, SIGABRT default actions passed\n");

    test_handler();
    test_sigkill();

    test_default_action(2);
    test_default_action(10);
    test_default_action(15);
    test_fault(11);
    test_alarm();
    say("*** SIGINT, SIGUSR1, SIGTERM, SIGSEGV, SIGALRM passed\n");

    test_sigpipe();
    say("*** Broken pipe delivered SIGPIPE and ignored SIGPIPE returned EPIPE\n");
    test_sigchld();
    say("*** Child exit delivered SIGCHLD and wait4 returned its status\n");

    test_fault(4);
    test_fault(5);
    test_fault(8);
    test_breakpoint_handler();
    say("*** CPU exceptions delivered SIGILL, SIGTRAP, SIGFPE\n");

    test_sigbus(1);  /* MAP_SHARED */
    test_sigbus(2);  /* MAP_PRIVATE */
    say("*** File mappings past EOF delivered SIGBUS\n");

    test_ignored_default(23);
    test_ignored_default(28);
    test_sigxcpu();
    say("*** SIGXCPU default action, ignore, and handler passed\n");
    test_default_action(25);
    test_default_action(26);
    say("*** Explicit SIGURG, SIGWINCH, SIGXFSZ, SIGVTALRM delivery passed\n");
    test_stop_continue();
    say("*** SIGSTOP, SIGCONT, and SIGKILL of a stopped child passed\n");
    finish(0);
}

__asm__(".global _start\n_start:\nxor %rbp,%rbp\n"
        "andq $-16,%rsp\ncall test_main\nud2\n");
