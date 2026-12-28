#include "GameDemo.h"

#if FREEINK_DEVICE_STICKY && defined(CROSSPOINT_SERIAL_TEST_HOOKS)
#include <HalTestSerial.h>

#include <cstdio>
#include <string_view>

namespace gameDemo {
namespace {
Command pending = Command::None;
bool handled = false;

const char* dialogName(game2048::Dialog dialog) {
  switch (dialog) {
    case game2048::Dialog::None:
      return "playing";
    case game2048::Dialog::Restart:
      return "confirm";
    case game2048::Dialog::Won:
      return "won";
    case game2048::Dialog::Over:
      return "over";
  }
  return "unknown";
}
}  // namespace

void begin() { HalTestSerial::begin(); }

void poll() {
  const char* line = HalTestSerial::readLine();
  if (!line) return;
  static constexpr struct {
    std::string_view text;
    Command command;
  } commands[] = {
      {"CMD:2048 OPEN", Command::Open},
      {"CMD:2048 START", Command::Start},
      {"CMD:2048 START CONFIRM", Command::Confirm},
      {"CMD:2048 MOVE LEFT", Command::Left},
      {"CMD:2048 MOVE RIGHT", Command::Right},
      {"CMD:2048 MOVE UP", Command::Up},
      {"CMD:2048 MOVE DOWN", Command::Down},
      {"CMD:2048 UNDO", Command::Undo},
      {"CMD:2048 STATE", Command::State},
      {"CMD:2048 BACK", Command::Back},
  };
  for (const auto& entry : commands) {
    if (entry.text == line) {
      pending = entry.command;
      return;
    }
  }
  HalTestSerial::reply("ERR COMMAND");
}

Command command() { return pending; }

void reply(const char* message) {
  HalTestSerial::reply(message);
  handled = true;
  pending = Command::None;
}

void report(const game2048::Game& game) {
  char text[192];
  int pos =
      snprintf(text, sizeof(text), "STATE %s score=%lu best=%lu undo=%d board=", dialogName(game.dialog()),
               static_cast<unsigned long>(game.current.score), static_cast<unsigned long>(game.best), game.canUndo);
  for (uint8_t tile : game.current.tiles) {
    if (pos < 0 || pos >= static_cast<int>(sizeof(text))) break;
    pos += snprintf(text + pos, sizeof(text) - pos, "%lu,", static_cast<unsigned long>(game2048::value(tile)));
  }
  if (pos > 0 && pos <= static_cast<int>(sizeof(text))) text[pos - 1] = '\0';
  reply(text);
}

bool endFrame() {
  if (pending != Command::None) HalTestSerial::reply("ERR SCREEN");
  pending = Command::None;
  const bool acted = handled;
  handled = false;
  return acted;
}
}  // namespace gameDemo
#endif
