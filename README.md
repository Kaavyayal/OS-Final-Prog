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

## How does a signal reach a thread?

First, `kill` looks up the target by its PID. A call with signal 0 just
checks if that PID exists. For most signals, the kernel sets a bit in the
target's process control block. If the same signal comes in again before
delivery, the bit is already set, so the kernel keeps the first sender.
`signal_lock` protects the pending bits, signal actions, and alarm deadline
when different cores access them. `fork` copies the actions and the calling
thread's mask. `execve` resets caught actions and leaves ignored signals
ignored.

Before a thread goes back to user mode, the scheduler checks its signals.
It handles a CPU fault first because that fault belongs to the thread that
caused it. The fault info tells the handler whether an address was unmapped,
access was denied, or a mapped page was past EOF. A page fault that demand
paging or copy-on-write can fix just retries the instruction. Next comes a
broken-pipe signal for the writer.
After that, the scheduler checks the process's pending signals in number
order and takes the first one the thread's mask allows.

## How does a handler return?

`rt_sigaction` can set an action and return the old one. Its mask size is
eight bytes. When the kernel runs a handler, it saves the thread's state and
puts a copy of the context and signal info on the user stack below the
x86-64 red zone. It puts the signal number, info pointer, and context
pointer in RDI, RSI, and RDX. The thread blocks the signal being handled and
any signals in the action's mask while the handler runs. The handler returns
through the `SA_RESTORER` trampoline, which calls `rt_sigreturn` to restore
the registers and the old mask. The signal test has an example trampoline.

The kernel accepts `SA_SIGINFO`, `SA_RESTORER`, and `SA_RESTART` in the action
flags. Delivery supplies the three handler arguments. Automatic syscall restart,
waking ordinary blocked syscalls for signal delivery, alternate signal stacks,
independent `sigprocmask`, real-time queues, and terminal job control are outside
this implementation. `alarm(0)` cancels the timer. At each signal check the
kernel compares the deadline with the current PIT tick count.

## What if a stopped thread is waiting on I/O?

The I/O can finish while the process is stopped. When the thread is ready to
go back to user mode, the scheduler sees the stopped flag and parks it.
`SIGCONT` puts the parked threads back on the ready queue, even when its
action is set to ignore. `SIGKILL` also releases parked threads so they can
exit. `wait4` reports exits only, including the terminating signal.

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
