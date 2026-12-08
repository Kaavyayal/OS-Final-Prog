/* Copyright (C) 2025 Ahmed Gheith and contributors.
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

#include "sched/event_loop.h"
#include "lib/print.h"
#include "proc/ccb.h"
#include "proc/tcb.h"
#include "boot/system_main.h"
#include "arch/pit.h"
#include "boot/system_main.h"

namespace impl {

Queue<Event, SpinLock> global_queue{};
Atomic<int64_t> global_pending{0};
Atomic<uint64_t> started = 0;
Atomic<uint64_t> finished = 0;

//check global without lock
Event *try_global() {
  if (global_pending.get() <= 0) {
    return nullptr;
  }
  if (Event *e = global_queue.remove()) {
    global_pending.fetch_sub(1);
    return e;
  }
  return nullptr;
}

void schedule_local(Event *event) {
  CCB *self = CCB::current();
  LockGuard g{self->local_queue_lock};
  self->local_queue[0].add(event);
}

namespace {

//pop highest priority in mlfq
Event *pop_local() {
  CCB *self = CCB::current();
  LockGuard g{self->local_queue_lock};
  return self->local_queue[0].remove();
}

Event *pop_demoted_local() {
  CCB *self = CCB::current();
  LockGuard g{self->local_queue_lock};
  for (uint32_t level = 1; level < impl::LEVELS; ++level) {
    if (Event *e = self->local_queue[level].remove()) {
      return e;
    }
  }
  return nullptr; //nothing demoted waiting in local
}

//work stealing only done with local and global queue are empty
Event *steal() {
  CCB *self = CCB::current();

  const uint64_t n = Sys::core_count;
  //go through cores to find something to steal
  for (uint64_t i = 1; i < n; ++i) {
    CCB *other = CCB::core_ccbs[(uint64_t(self->id) + i) % n];
    if (other == nullptr) {
      continue;
    }
    LockGuard g{other->local_queue_lock};
    for (auto &level : other->local_queue) { //find highest priority work to steal
      if (Event *e = level.remove()) {
        return e;
      }
    }
  }
  return nullptr; //nothing to steal
}

//check local queue, global queue, then peer's queues for work
Event *next_event() {
  CCB *self = CCB::current();
  uint64_t currTime = Pit::jiffies.get();
  //periodalically check global queue even when local has work to avoid starvation
  if (currTime >= self->next_global_check) {
    self->next_global_check = currTime + GLOB_CHECK_TIMER;
    if (Event *e = try_global()) {
      return e;
    }
  }
  
  if (Event *e = pop_local()) { //specifically for sync wakeups
    return e;
  }
  //level 0 is global queue
  if (Event *e = try_global()) {
    return e;
  }
  if (Event *e = pop_demoted_local()) {
    return e;
  }
  if (currTime < self->next_steal_check) {
    return nullptr; //can't steal too often
  }
  self->next_steal_check = currTime + STEAL_RETRY_TIMER;
  return steal();
}

}

[[noreturn]]
void event_loop(bool shutdown_when_done) {
  while ((started == 0) || (finished != started)) {
    // Queue locks mask interrupts. Allow a full instruction window outside
    // their STI shadow so timer delivery progresses under kernel-only load.
    asm volatile("sti; nop; nop" ::: "memory");
    // Drop a finished thread even when other runnable work keeps the
    // queue nonempty: its last reference must not delay child reaping.
    if (CCB::current()->running.thread()->ended())
      Thread::kernel().enter();
    
    Event *event = next_event();
    
    if (event) {
      event->dispatch();
    } else {
      // Leave an interruptible idle window even with no runnable user.
      // The periodic APIC interrupt also bounds remote-queue wake latency.
      asm volatile("sti; hlt" ::: "memory");
      // Idle: let go of an ended thread so its memory can be freed.
      if (CCB::current()->running.thread()->ended()) {
        Thread::kernel().enter();
      }
    }
  }
  if (shutdown_when_done) {
    KPRINT("event_loop: all done started=? finished=?, shutting down\n",
           Dec(started.get()), Dec(finished.get()));
    shutdown(true);
  }
  while (true) {
    asm volatile("hlt");
  }
}

} // namespace impl
