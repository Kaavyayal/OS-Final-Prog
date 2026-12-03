#include "proc/signals.h"
#include "arch/pit.h"
#include "lib/print.h"
#include "proc/pcb.h"
#include "proc/tcb.h"
namespace {
struct Entry {
  uint64_t pid;
  WeakRef<PCB> pcb;
  bool reaped = false;
  Entry *next = nullptr;
};
SpinLock registry_lock;
Entry *registry = nullptr;
} // namespace
namespace Signals {
void register_process(Process p) {
  // A weak reference avoids keeping zombies' address spaces alive.
  auto e = new Entry{p->pid, {}};
  e->pcb = p.weak();
  LockGuard g{registry_lock};
  e->next = registry;
  registry = e;
}
Process find(int pid) {
  LockGuard g{registry_lock};
  for (auto e = registry; e; e = e->next)
    if (e->pid == uint64_t(pid))
      return Process::promote(e->pcb);
  return {};
}
bool exists(int pid) {
  LockGuard g{registry_lock};
  for (auto e = registry; e; e = e->next)
    if (e->pid == uint64_t(pid))
      return !e->reaped;
  return false;
}
void reap(int pid) {
  LockGuard g{registry_lock};
  for (auto e = registry; e; e = e->next)
    if (e->pid == uint64_t(pid)) {
      e->reaped = true;
      return;
    }
}
// Hold signal_lock so a thread can't park after we wake the stopped list.
static void resume_stopped(const Process &target) {
  target->stopped = false;
  while (target->stopped_threads != nullptr) {
    Thread thread = std::move(target->stopped_threads);
    target->stopped_threads = std::move(thread->next_stopped);
    std::move(thread).schedule();
  }
}

void release_stopped(Process target) {
  LockGuard g{target->signal_lock};
  resume_stopped(target);
}

bool park_if_stopped(Thread thread) {
  auto target = thread->process;
  LockGuard g{target->signal_lock};
  if (!target->stopped || target->exiting())
    return false;
  thread->next_stopped = std::move(target->stopped_threads);
  target->stopped_threads = std::move(thread);
  return true;
}

void post_standard(Process target, int sig, uint64_t sender) {
  LockGuard g{target->signal_lock};
  if (target->exiting())
    return;
  if (sig == sigstop) {
    // A new stop cancels a continue handler that hasn't run yet.
    target->pending &= ~bit(sigcont);
    target->stopped = true;
    return;
  }
  if (sig == sigcont)
    resume_stopped(target);

  const auto &action = target->actions[sig];
  if (action.handler == 1 ||
      (action.handler == 0 && default_ignored(sig)))
    return;

  // Keep the first sender if this signal is already pending.
  const auto mask = bit(sig);
  if (!(target->pending & mask)) {
    target->senders[sig] = sender;
    target->pending |= mask;
  }
}

bool pending(Thread t) {
  auto p = t->process;
  LockGuard g{p->signal_lock};
  if (p->alarm_at && Pit::jiffies.get() >= p->alarm_at) {
    p->alarm_at = 0;
    if (!(p->pending & bit(14))) {
      p->senders[14] = 0;
      p->pending |= bit(14);
    }
  }
  return p->stopped || t->fault_signal ||
         (t->broken_pipe_pending && !(t->blocked & bit(13))) ||
         (p->pending & ~t->blocked);
}
void fault(Thread t, uint64_t address, int code, int sig, int vector,
           uint64_t error) {
  // A synchronous exception belongs to the thread that took it.
  t->fault_code = code;
  t->fault_signal = sig;
  t->fault_vector = vector;
  t->fault_error = error;
  t->fault_address = address;
  t.schedule();
}
sync<void> deliver(Thread t) {
  auto p = t->process;
  PCB::Action action;
  int sig = 0;
  bool fault = false;
  uint64_t sender = 0;
  {
    LockGuard g{p->signal_lock};
    fault = t->fault_signal != 0;
    if (fault) {
      sig = t->fault_signal;
      t->fault_signal = 0;
    } else if (t->broken_pipe_pending && !(t->blocked & bit(13))) {
      // A broken pipe signals the writer. kill(SIGPIPE) is process-directed.
      sig = 13;
      t->broken_pipe_pending = false;
    } else {
      for (int i = 1; i <= standard_max; ++i)
        if ((p->pending & ~t->blocked) & bit(i)) {
          sig = i;
          p->pending &= ~bit(i);
          sender = p->senders[i];
          break;
        }
    }
    if (!sig)
      co_return;
    action = p->actions[sig];
  }
  if (!fault &&
      (action.handler == 1 ||
       (action.handler == 0 && default_ignored(sig))))
    co_return;
  if (action.handler <= 1 || (fault && (t->blocked & bit(sig))) ||
      action.handler >= (1ULL << 47) || !action.restorer ||
      !(action.flags & 0x4000000)) {
    p.exit_group(wait_status::killed(fault || action.handler == 0 ? sig : 11));
    t.exit(0);
    co_return;
  }
  auto frame = new TCB::SignalFrame;
  frame->saved.copy_from(t->state);
  frame->blocked = t->blocked;
  frame->next = t->signal_frames;
  // Red zone plus Linux-compatible ucontext and siginfo, on the user stack.
  uint64_t base = ((t->state.rsp - 128 - 1024) & ~uint64_t(15)) - 8;
  alignas(uint64_t) char data[1024]{};
  auto words = reinterpret_cast<uint64_t *>(data);
  words[0] = action.restorer;
  uint64_t *r = reinterpret_cast<uint64_t *>(data + 8 + 40);
  auto &s = t->state;
  r[0] = s.r8;
  r[1] = s.r9;
  r[2] = s.r10;
  r[3] = s.r11;
  r[4] = s.r12;
  r[5] = s.r13;
  r[6] = s.r14;
  r[7] = s.r15;
  r[8] = s.rdi;
  r[9] = s.rsi;
  r[10] = s.rbp;
  r[11] = s.rbx;
  r[12] = s.rdx;
  r[13] = s.rax;
  r[14] = s.rcx;
  r[15] = s.rsp;
  r[16] = s.rip;
  r[17] = s.rflags;
  r[18] = 0x002b000000000033ULL;
  r[19] = fault ? t->fault_error : 0;
  r[20] = fault ? t->fault_vector : 0;
  r[21] = t->blocked;
  r[22] = fault && t->fault_vector == 14 ? t->fault_address : 0;
  *reinterpret_cast<uint64_t *>(data + 8 + 296) = t->blocked;
  int *info = reinterpret_cast<int *>(data + 512);
  info[0] = sig;
  info[1] = 0;
  info[2] = fault ? t->fault_code : 0;
  *reinterpret_cast<uint64_t *>(data + 528) = fault ? t->fault_address : sender;
  frame->user_context = base + 8;
  if (!co_await VMM::copy_out(p, VA{base}, data, sizeof(data))) {
    delete frame;
    p.exit_group(wait_status::killed(11));
    t.exit(0);
    co_return;
  }
  t->signal_frames = frame;
  // Block this signal during its handler. rt_sigreturn restores the old mask.
  t->blocked |= action.mask | bit(sig);
  s.rsp = base;
  s.rip = action.handler;
  s.rdi = sig;
  s.rsi = base + 512;
  s.rdx = base + 8;
  co_return;
}
} // namespace Signals

extern "C" [[noreturn]] void userGeneralProtection(uint64_t error) {
  sti();
  Signals::fault(Thread::current(), 0, 1, 11, 13, error);
  CCB::restart_event_loop();
}

extern "C" [[noreturn]] void kernelCpuException(unsigned vector, uint64_t rip) {
  KPANIC("CPU exception ? in kernel mode at ?\n", vector, rip);
}

extern "C" [[noreturn]] void userCpuException(unsigned vector) {
  sti();
  const auto &thread = Thread::current();
  const int sig = vector == 0 ? 8 : vector == 3 ? 5 : 4;
  // Divide error and breakpoint use reason 1, invalid opcode uses ILL_ILLOPN.
  const int code = vector == 6 ? 2 : 1;
  Signals::fault(thread, thread->state.rip, code, sig, int(vector));
  CCB::restart_event_loop();
}
