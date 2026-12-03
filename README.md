# Kernel signals

This branch implements a subset of Linux x86-64 signals in the course kernel.
The original assignment and build notes are in [README](README).

## Supported signals

Every signal in this table can be sent explicitly with `kill(pid, sig)`.
Catchable signals support a user handler, `SIG_DFL`, and `SIG_IGN` through
`rt_sigaction`. For synchronous CPU faults, an ignored or masked signal
terminates the process to avoid retrying the same fault indefinitely.

| Signal | Number | Default action | Other sources in this kernel |
| --- | ---: | --- | --- |
| SIGHUP | 1 | Terminate | Explicit delivery only |
| SIGINT | 2 | Terminate | Explicit delivery only |
| SIGQUIT | 3 | Terminate | Explicit delivery only |
| SIGILL | 4 | Terminate | Invalid opcode, such as `ud2` |
| SIGTRAP | 5 | Terminate | Breakpoint instruction, `int3` |
| SIGABRT | 6 | Terminate | Explicit delivery only |
| SIGBUS | 7 | Terminate | Access to a whole page past EOF in a shared or private file mapping |
| SIGFPE | 8 | Terminate | Integer divide exception, including divide by zero |
| SIGKILL | 9 | Terminate | Bypasses the pending mask and user handlers |
| SIGUSR1 | 10 | Terminate | Explicit delivery only |
| SIGSEGV | 11 | Terminate | Invalid address, protection violation, or general-protection fault in user mode |
| SIGUSR2 | 12 | Terminate | Explicit delivery only |
| SIGPIPE | 13 | Terminate | A write to a pipe with no readers signals the writing thread |
| SIGALRM | 14 | Terminate | Expiration of a one-shot `alarm` |
| SIGTERM | 15 | Terminate | Explicit delivery only |
| SIGCHLD | 17 | Ignore | A child exits. Its exit status remains available through `wait4` |
| SIGCONT | 18 | Resume | Explicit delivery resumes the process even if the signal is ignored or masked |
| SIGSTOP | 19 | Stop | Explicit delivery stops the process at user-return boundaries. Uncatchable and unblockable |
| SIGURG | 23 | Ignore | Explicit delivery only |
| SIGXCPU | 24 | Terminate | Explicit delivery only |
| SIGXFSZ | 25 | Terminate | Explicit delivery only |
| SIGVTALRM | 26 | Terminate | Explicit delivery only |
| SIGWINCH | 28 | Ignore | Explicit delivery only |

Termination status encodes the signal in the low seven bits of the `wait4`
status word. The kernel does not write core dumps. A broken-pipe write returns
`-EPIPE` if zero bytes were written, or the partial byte count otherwise. A
handler or ignored disposition lets the caller see that result.

## From signal to handler

1. [The syscall dispatcher](kernel/syscall/extended.cc) handles `kill` (62),
   `alarm` (37), `rt_sigaction` (13), and `rt_sigreturn` (15). `kill` takes a
   positive PID. Signal 0 checks PID existence. `alarm(0)` cancels the timer.
   `rt_sigaction` uses an eight-byte mask and can return the previous action.
2. [The process control block](kernel/proc/pcb.h) stores dispositions, pending
   bits, sender PIDs, and the alarm deadline under `signal_lock`. Repeated
   process-directed signals coalesce while pending and retain the first sender.
   `fork` inherits dispositions and the calling thread's mask. `execve`
   resets caught dispositions and preserves explicit ignores.
3. [The exception stubs](kernel/arch/machine.S) and
   [page-fault handler](kernel/mm/vmm.cc) report synchronous faults on the
   faulting thread. Page faults resolved by demand paging or copy-on-write
   retry the instruction. Exception metadata distinguishes mapping errors,
   access errors, and pages beyond a mapped file's EOF.
4. [The scheduler](kernel/proc/thread.cc) checks for signals before resuming a
   user thread. [Delivery](kernel/proc/signals.cc) handles synchronous faults
   first, then a pending broken-pipe notification for the writer, then eligible
   process-directed signals in signal-number order. An eligible thread may
   consume a process-directed signal when its mask allows it.
5. For a user handler, delivery places a context and signal information on the
   user stack, preserves the x86-64 red zone, and passes the signal number,
   signal info pointer, and context pointer in RDI, RSI, and RDX. The handler
   mask and current signal are blocked while the handler runs. A handler must
   supply an `SA_RESTORER` trampoline that invokes `rt_sigreturn` to restore
   registers and the saved mask. The supplied test includes one.

The kernel accepts `SA_SIGINFO`, `SA_RESTORER`, and `SA_RESTART` in the action
flags. Delivery supplies the three handler arguments. Automatic syscall restart,
waking ordinary blocked syscalls for signal delivery, alternate signal stacks,
independent `sigprocmask`, real-time queues, and terminal job control are outside
this implementation. Alarms are checked at user-return boundaries using PIT ticks.

`SIGSTOP` parks threads when they are ready to return to user mode. A blocked
syscall can finish while the process is stopped, and its thread then parks at
the same boundary. `SIGCONT` requeues parked threads and can also invoke a
handler. `SIGKILL` releases parked threads so they can exit. `wait4` reports
termination status and does not report stop or continue transitions.

## Build and run the signal test

Use the course x86-64 Linux setup with GCC/G++ 14, QEMU
(`qemu-system-x86_64`), GNU Make, GNU time and timeout, and the image tools
`sgdisk`, `mkfs.ext2`, and `mtools`. Set `TOOLS_DIR` to the course compiler's
bin directory if needed. From the repository root, run:

```sh
make -C signals.dir/sbin/src CC=gcc-14
make -s signals.test
cat signals.result
```

The first command builds the test's static `/sbin/init`. The second boots it in
QEMU and compares its serial output with [signals.ok](signals.ok). The test
covers handler return, previous-action queries, invalid action output pointers,
default termination and ignore behavior, SIGKILL, alarm expiration, broken
pipes, child notification, CPU exceptions, both kinds of file mapping past
EOF, and stopping, continuing, and killing stopped children. For a failure,
inspect `signals.diff`, `signals.debug`, and
`signals.failure`. Run the existing MAP_SHARED test with `make -s kaavyay.test`.
