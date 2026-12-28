#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY && defined(CROSSPOINT_SERIAL_TEST_HOOKS)
#include "Game2048.h"

namespace gameDemo {
enum class Command { None, Open, Start, Confirm, Left, Right, Up, Down, Undo, State, Back };
void begin();
void poll();
Command command();
void reply(const char* message);
void report(const game2048::Game& game);
bool endFrame();
}  // namespace gameDemo
#endif
