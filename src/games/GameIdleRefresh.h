#pragma once

#include <atomic>
#include <cstdint>

// Only the Sticky game activities include this timer.
#ifndef TOOLKIT_IDLE_REFRESH_MS
#define TOOLKIT_IDLE_REFRESH_MS 5000
#endif

// Sticky HALF uses the same waveform as FULL.
#ifndef TOOLKIT_IDLE_REFRESH_FULL
#define TOOLKIT_IDLE_REFRESH_FULL 0
#endif
static_assert(TOOLKIT_IDLE_REFRESH_FULL == 0 || TOOLKIT_IDLE_REFRESH_FULL == 1);

class GameIdleRefresh {
 public:
  // The input loop may interrupt a queued repeat while the render task owns RenderLock.
  void contact() { interrupted.store(true); }

  // All other operations run with RenderLock held, or before the first paint.
  void cancel() {
    if (state != State::Stopped) state = State::Idle;
  }
  void stop() { state = State::Stopped; }

  bool poll(uint32_t now) {
#if TOOLKIT_IDLE_REFRESH_MS > 0
    if (state != State::Waiting) return false;
    if (interrupted.exchange(false)) paintedAt = now;
    if (now - paintedAt >= TOOLKIT_IDLE_REFRESH_MS) {
      state = State::Due;
      return true;
    }
#else
    (void)now;
#endif
    return false;
  }

  bool full() const { return TOOLKIT_IDLE_REFRESH_FULL && state == State::Due; }

  // Check after composing the current board and immediately before display submission.
  bool present(uint32_t visit) {
    if (state == State::Stopped) return false;
    if (visit != lastVisit) {
      lastVisit = visit;
      cancel();
    }
    if (state == State::Due && interrupted.load()) {
      state = State::Waiting;
      return false;
    }
    return true;
  }

  void rendered(uint32_t now) {
#if TOOLKIT_IDLE_REFRESH_MS > 0
    if (state == State::Stopped) return;
    if (state == State::Due) {
      state = State::Idle;
      return;
    }
    interrupted.store(false);
    paintedAt = now;
    state = State::Waiting;
#else
    (void)now;
#endif
  }

 private:
  enum class State : uint8_t { Idle, Waiting, Due, Stopped };
  State state = State::Idle;
  std::atomic<bool> interrupted{false};
  uint32_t lastVisit = 0;
#if TOOLKIT_IDLE_REFRESH_MS > 0
  uint32_t paintedAt = 0;
#endif
};
