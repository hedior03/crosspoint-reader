#include <CredentialIntegrity.h>
#include <HalStorage.h>

#include <algorithm>
#include <cassert>
#include <cstdio>

#include "games/GameDemo.h"
#include "games/GameStore.h"

using namespace game2048;
namespace {
unsigned draws = 0;
unsigned roll = 0;

uint32_t lastSlot(uint32_t limit) {
  assert(limit > 0);
  return draws++ % 2 ? roll : limit - 1;
}

void spawns() {
  for (roll = 0; roll < 10; ++roll) {
    draws = 0;
    Game g;
    g.start(lastSlot);
    assert(draws == 4 && g.current.score == 0 && !g.canUndo);
    assert(std::count(g.current.tiles.begin(), g.current.tiles.end(), 0) == 14);
    assert(g.current.tiles[14] == (roll == 9 ? 2 : 1));
    assert(g.current.tiles[15] == g.current.tiles[14]);
  }
  roll = draws = 0;
}

void moves() {
  Game g;
  g.current.tiles = {1, 1, 1, 1, 1, 1, 2, 0, 3, 0, 3, 3, 0, 0, 0, 0};
  const auto before = g.current;
  assert(g.move(Direction::Left, lastSlot));
  assert((g.current.tiles == Board{2, 2, 0, 0, 2, 2, 0, 0, 4, 3, 0, 0, 0, 0, 0, 1}));
  assert(g.current.score == 28 && g.best == 28 && draws == 2);
  assert(g.undo() && !g.undo());
  assert(g.current.tiles == before.tiles && g.current.score == 0 && g.best == 28);
  assert(g.move(Direction::Right, lastSlot));
  assert((g.current.tiles == Board{0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 3, 4, 0, 0, 0, 1}));
  assert(g.undo());
  g.current.tiles = {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 2};
  assert(g.move(Direction::Up, lastSlot));
  assert((g.current.tiles == Board{2, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}));
  assert(g.current.score == 4);
  assert(g.undo() && g.move(Direction::Down, lastSlot));
  assert((g.current.tiles == Board{0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 1}));
  assert(g.move(Direction::Right, lastSlot));
  const auto turn = g.current;
  const unsigned count = draws;
  assert(!g.move(Direction::Right, lastSlot));
  assert(draws == count && g.current.tiles == turn.tiles && g.current.score == turn.score && g.canUndo);
  assert(g.undo() && g.current.score == 4);
}

void dialogs() {
  Game g;
  g.current.tiles = {10, 10, 1};
  assert(g.move(Direction::Left, lastSlot) && g.dialog() == Dialog::Won);
  assert(g.current.score == 2048 && !g.move(Direction::Left, lastSlot));
  assert(g.keepPlaying() && g.dialog() == Dialog::None && g.current.continued);
  assert(g.undo() && !g.current.continued && g.current.score == 0);
  assert(g.move(Direction::Right, lastSlot) && g.dialog() == Dialog::Won);
  const auto won = g.current;
  assert(!g.confirmRestart(lastSlot));
  assert(g.requestRestart() && !g.requestRestart() && g.dialog() == Dialog::Restart);
  assert(!g.move(Direction::Down, lastSlot) && !g.undo() && g.keepPlaying());
  assert(g.dialog() == Dialog::Won && g.current.tiles == won.tiles);
  assert(g.requestRestart() && g.confirmRestart(lastSlot));
  assert(g.best == 2048 && !g.canUndo && g.dialog() == Dialog::None);
  g.current.tiles = {1, 2, 1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 2, 2};
  const auto active = g.current;
  assert(g.current.hasMoves());
  // Final row becomes 4,2,8,2. The 2 at the end is a spawn.
  assert(g.move(Direction::Left, lastSlot));
  assert(!g.current.hasMoves() && g.dialog() == Dialog::Over);
  assert(!g.move(Direction::Up, lastSlot) && g.undo() && g.current.tiles == active.tiles);
  assert(g.move(Direction::Left, lastSlot) && g.confirmRestart(lastSlot));
  assert(g.current.score == 0 && g.best == 2048);
  g.current.tiles = {1, 2, 1, 2, 1, 3, 2, 1, 2, 1, 3, 2, 1, 2, 1, 3};
  assert(g.current.hasMoves());
}

void persistence() {
  GameStore store;
  Game g;
  assert(!store.load(g));
  g.current.tiles = {10, 10};
  assert(store.save(g));
  const auto saved = Storage.files;
  Game fresh;
  GameStore missed;
  Storage.failExists = true;
  assert(!missed.load(fresh));
  Storage.failExists = false;
  assert(!missed.save(fresh) && !missed.save(fresh) && Storage.files == saved);
  const auto old = g.current;
  assert(g.move(Direction::Left, lastSlot) && g.keepPlaying() && store.save(g));
  assert(Storage.files.size() == 2);
  Game loaded;
  assert(GameStore{}.load(loaded) && loaded.current.tiles == g.current.tiles && loaded.current.continued);
  assert(loaded.best == 2048 && loaded.current.score == 2048 && loaded.undo());
  assert(loaded.current.tiles == old.tiles && loaded.best == 2048 && loaded.current.score == 0);
  auto& newest = Storage.files.begin()->second;
  const auto good = newest;
  assert(good.size() == 60);
  for (size_t n = 0; n < good.size(); ++n) {
    newest = good;
    newest[n] ^= 1;
    assert(GameStore{}.load(loaded) && loaded.current.tiles == old.tiles);
  }
  newest.push_back(0);
  assert(GameStore{}.load(loaded) && loaded.current.tiles == old.tiles);
  newest = good;
  newest[20] = 255;
  const auto crc = credential_integrity::crc32({reinterpret_cast<const char*>(newest.data()), 56});
  std::memcpy(newest.data() + 56, &crc, 4);
  assert(GameStore{}.load(loaded) && loaded.current.tiles == old.tiles);
  newest = good;
  Storage.shortWrite = true;
  assert(!store.save(loaded));
  assert(GameStore{}.load(loaded) && loaded.current.tiles == g.current.tiles);
  Storage.shortWrite = false;
  Storage.failClose = true;
  assert(!store.save(loaded));
  Storage.failClose = false;
  Storage.failRead = true;
  GameStore unavailable;
  assert(!unavailable.load(loaded) && !unavailable.save(g));
  Storage.failRead = false;
  for (auto& entry : Storage.files) entry.second.resize(2);
  assert(!GameStore{}.load(loaded));
}

void serial() {
  using gameDemo::Command;
  auto& port = BoardConfig::port;
  gameDemo::begin();
  port.input = "CMD:2048 MOVE UP\r\nCMD:2048 START CONFIRM\n";
  gameDemo::poll();
  assert(gameDemo::command() == Command::Up && !gameDemo::endFrame());
  assert(port.output == "ERR SCREEN" && gameDemo::command() == Command::None);
  gameDemo::poll();
  assert(gameDemo::command() == Command::Confirm);
  gameDemo::reply("OK");
  assert(gameDemo::endFrame() && port.output == "OK");
  port.input = std::string(64, 'X') + "CMD:2048 START CONFIRM\n";
  while (port.available()) {
    gameDemo::poll();
    assert(gameDemo::command() == Command::None);
  }
  assert(port.output == "ERR COMMAND");
  port.input = std::string("CMD:2048 OPEN") + '\0' + "junk\nCMD:KEY HOME\nCMD:2048 STATE\n";
  for (int i = 0; i < 2; ++i) {
    gameDemo::poll();
    assert(gameDemo::command() == Command::None && port.output == "ERR COMMAND");
  }
  gameDemo::poll();
  assert(gameDemo::command() == Command::State);
  Game game;
  game.start(lastSlot);
  gameDemo::report(game);
  assert(gameDemo::endFrame() &&
         port.output == "STATE playing score=0 best=0 undo=0 board=0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2");
}
}  // namespace

int main() {
  spawns();
  moves();
  dialogs();
  persistence();
  serial();
  puts("Sticky 2048 engine, persistence and demo protocol tests passed.");
}
