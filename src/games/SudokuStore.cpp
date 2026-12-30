#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <CredentialIntegrity.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstddef>

#include "Sudoku.h"

namespace sudoku {
namespace {
constexpr const char* PATHS[] = {"/.crosspoint/sudoku-a.bin", "/.crosspoint/sudoku-b.bin"};
constexpr uint32_t MAGIC = 0x01554453;  // SDU, version 1 on little-endian Sticky.
struct Record {
  uint32_t magic;
  uint32_t generation;
  Game game;
  uint32_t crc;
};
static_assert(sizeof(Game) == 232 && offsetof(Game, difficulty) == 166 && offsetof(Game, undos) == 168);
static_assert(sizeof(Record) == 244 && offsetof(Record, crc) == 240);
uint32_t checksum(const Record& r) {
  return credential_integrity::crc32({reinterpret_cast<const char*>(&r), offsetof(Record, crc)});
}
}  // namespace

bool Store::load(Game& game) {
  bool found = false;
  for (unsigned slot = 0; slot < 2; ++slot) {
    if (!Storage.exists(PATHS[slot])) continue;
    HalFile file;
    Record r{};
    if (!Storage.openFileForRead("SUDOKU", PATHS[slot], file) ||
        (file.fileSize64() == sizeof(r) && file.read(&r, sizeof(r)) != sizeof(r))) {
      LOG_ERR("SUDOKU", "Cannot read slot %u, disabling writes", slot);
      readable = false;
      continue;
    }
    known[slot] = true;
    if (file.fileSize64() != sizeof(r) || r.magic != MAGIC || r.crc != checksum(r) || (r.generation & 1U) != slot ||
        !r.game.valid()) {
      LOG_ERR("SUDOKU", "Invalid save slot %u", slot);
      continue;
    }
    if (found && static_cast<int32_t>(r.generation - generation) <= 0) continue;
    game = r.game;
    generation = r.generation;
    found = true;
  }
  return found;
}

bool Store::save(const Game& game) {
  if (!readable || !game.valid() || !Storage.ensureDirectoryExists("/.crosspoint")) return false;
  Record r{MAGIC, generation + 1, game, 0};
  r.crc = checksum(r);
  // A failed lookup can look like an absent file. Never truncate a slot we did not open.
  const unsigned slot = r.generation & 1U;
  auto file = Storage.open(PATHS[slot], O_WRONLY | (known[slot] ? O_TRUNC : (O_CREAT | O_EXCL)));
  if (!file) {
    if (!known[slot]) {
      LOG_ERR("SUDOKU", "Cannot safely create slot %u, disabling writes", slot);
      readable = false;
    }
    return false;
  }
  known[slot] = true;
  const bool complete = file.write(&r, sizeof(r)) == sizeof(r);
  if (!file.close() || !complete) return false;
  generation = r.generation;
  return true;
}
}  // namespace sudoku
#endif
