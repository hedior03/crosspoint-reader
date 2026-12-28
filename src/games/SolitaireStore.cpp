#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <CredentialIntegrity.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstddef>

#include "SolitaireStore.h"

namespace solitaire {
namespace {
constexpr const char* PATHS[] = {"/.crosspoint/solitaire-a.bin", "/.crosspoint/solitaire-b.bin"};
constexpr uint32_t MAGIC = 0x014c4f53;  // SOL, version 1. Sticky uses little-endian fields.
struct Record {
  uint32_t magic;
  uint32_t generation;
  uint32_t canUndo;
  Position current;
  Position previous;
  uint32_t checksum;
};
static_assert(sizeof(Position) == 76 && offsetof(Position, moves) == 72);
static_assert(sizeof(Record) == 168 && offsetof(Record, checksum) == 164);

uint32_t checksum(const Record& record) {
  return credential_integrity::crc32({reinterpret_cast<const char*>(&record), offsetof(Record, checksum)});
}

bool valid(const Record& r) {
  return r.magic == MAGIC && r.checksum == checksum(r) && r.canUndo <= 1 && r.current.valid() &&
         (!r.canUndo || (r.previous.valid() && !r.previous.won()));
}
}  // namespace

bool Store::load(Game& game) {
  bool found = false;
  for (unsigned slot = 0; slot < 2; ++slot) {
    if (!Storage.exists(PATHS[slot])) continue;
    HalFile file;
    Record r{};
    if (!Storage.openFileForRead("SOL", PATHS[slot], file) ||
        (file.fileSize64() == sizeof(r) && file.read(&r, sizeof(r)) != sizeof(r))) {
      LOG_ERR("SOL", "Cannot read slot %u, disabling writes", slot);
      readable = false;
      continue;
    }
    known[slot] = true;
    if (file.fileSize64() != sizeof(r) || !valid(r) || (r.generation & 1U) != slot) {
      LOG_ERR("SOL", "Invalid slot %u", slot);
      continue;
    }
    if (found && static_cast<int32_t>(r.generation - generation) <= 0) continue;
    generation = r.generation;
    game.current = r.current;
    game.previous = r.previous;
    game.canUndo = r.canUndo;
    game.selection = {};
    game.forgetTap();
    found = true;
  }
  return found;
}

bool Store::save(const Game& game) {
  if (!readable || !Storage.ensureDirectoryExists("/.crosspoint")) return false;
  Record r{MAGIC, generation + 1, game.canUndo, game.current, {}, 0};
  if (game.canUndo) r.previous = game.previous;
  r.checksum = checksum(r);
  // A failed lookup can look like an absent file. Never truncate a slot we did not open.
  const unsigned slot = r.generation & 1U;
  auto file = Storage.open(PATHS[slot], O_WRONLY | (known[slot] ? O_TRUNC : (O_CREAT | O_EXCL)));
  if (!file) {
    if (!known[slot]) {
      LOG_ERR("SOL", "Cannot safely create slot %u, disabling writes", slot);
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
}  // namespace solitaire
#endif
