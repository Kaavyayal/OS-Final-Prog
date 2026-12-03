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

#include "lib/shared.h"
#include "sched/atomic.h"
#include "sched/event.h"
#include "sched/queue.h"
#include "sched/spin_lock.h"
#include <coroutine>

namespace impl {

constexpr uint32_t LEVELS = 4; //0 highest priority in mlfq
constexpr uint32_t TIMER[LEVELS] = {4, 8, 16, 32}; //ticks a thread gets before demoting a level
constexpr uint64_t BOOST_TIMER = 200; //when hits 0, boost to level 0
constexpr uint64_t GLOB_CHECK_TIMER = 61; //check global queue
constexpr uint64_t STEAL_RETRY_TIMER = 8; //don't try to steal more often than this

extern Queue<Event, SpinLock> global_queue;
extern Atomic<int64_t> global_pending;
void schedule_local(Event *event);

[[noreturn]] void event_loop(bool shutdown_when_done);
extern Atomic<uint64_t> started;
extern Atomic<uint64_t> finished;

} // namespace impl
