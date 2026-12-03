#pragma once

#include "proc/thread.h"
#include "sched/sync.h"

namespace Signals {
inline constexpr int standard_max = 31;
inline constexpr int sigkill = 9;
inline constexpr int sigcont = 18;
inline constexpr int sigstop = 19;

constexpr bool catchable(int sig) {
  switch (sig) {
  case 1:  // SIGHUP
  case 2:  // SIGINT
  case 3:  // SIGQUIT
  case 4:  // SIGILL
  case 5:  // SIGTRAP
  case 6:  // SIGABRT
  case 7:  // SIGBUS
  case 8:  // SIGFPE
  case 10: // SIGUSR1
  case 11: // SIGSEGV
  case 12: // SIGUSR2
  case 13: // SIGPIPE
  case 14: // SIGALRM
  case 15: // SIGTERM
  case 17: // SIGCHLD
  case sigcont:
  case 23: // SIGURG
  case 24: // SIGXCPU
  case 25: // SIGXFSZ
  case 26: // SIGVTALRM
  case 28: // SIGWINCH
    return true;
  default:
    return false;
  }
}

constexpr bool default_ignored(int sig) {
  return sig == 17 || sig == sigcont || sig == 23 || sig == 28;
}

// The caller supplies a valid, nonzero signal number.
constexpr uint64_t bit(int sig) { return uint64_t{1} << (sig - 1); }

void post_standard(Process target, int sig, uint64_t sender = 0);
bool park_if_stopped(Thread);
void release_stopped(Process);
bool pending(Thread);
sync<void> deliver(Thread);
void register_process(Process);
Process find(int);
bool exists(int);
void reap(int);
void fault(Thread, uint64_t address, int code = 1, int sig = 11,
           int vector = 14, uint64_t error = 0);
} // namespace Signals

namespace Futex {
void cancel(Process);
void wake(Process, uint64_t, int);
} // namespace Futex
