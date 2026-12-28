#include <cassert>
#include <cstdint>

#include "games/GameIdleRefresh.h"

#ifndef EXPECT_IDLE_FULL
#define EXPECT_IDLE_FULL 0
#endif

int main() {
  GameIdleRefresh timer;
  assert(!timer.full() && !timer.poll(100000));
  assert(timer.present(1));
  timer.rendered(100);
#if TOOLKIT_IDLE_REFRESH_MS > 0
  constexpr uint32_t delay = TOOLKIT_IDLE_REFRESH_MS;
  assert(!timer.full() && !timer.poll(100 + delay - 1));
  assert(timer.poll(100 + delay));
  assert(timer.full() == EXPECT_IDLE_FULL);
  assert(!timer.poll(100 + delay + 1));
  assert(timer.present(1));
  timer.rendered(5000);
  assert(!timer.full() && !timer.poll(5000 + delay));
  assert(!timer.poll(5000 + 3 * delay));
  timer.contact();
  assert(!timer.poll(5000 + 5 * delay));
  timer.rendered(6000);
  timer.contact();
  assert(!timer.poll(6000 + delay));
  assert(timer.poll(6000 + 2 * delay));
  timer.contact();
  assert(!timer.present(1));
  assert(!timer.poll(6000 + 3 * delay));
  assert(timer.poll(6000 + 4 * delay));
  assert(timer.present(2) && !timer.full());  // Returning from a covering activity.
  timer.rendered(UINT32_MAX - 10);
  assert(timer.poll(delay - 11));
  timer.cancel();
  assert(!timer.full() && !timer.poll(20000));
  timer.rendered(20000);
  timer.cancel();
  timer.rendered(20001);
  assert(!timer.poll(20000 + delay));
  assert(timer.poll(20001 + delay));
  assert(timer.full() == EXPECT_IDLE_FULL);
#else
  assert(!timer.poll(UINT32_MAX) && !timer.full());
#endif
  timer.stop();
  assert(!timer.present(2));
  assert(!timer.full());
  timer.cancel();
  timer.rendered(0);
  assert(!timer.full() && !timer.poll(UINT32_MAX));
}
