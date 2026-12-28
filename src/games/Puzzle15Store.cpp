#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <CredentialIntegrity.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstddef>

#include "Puzzle15.h"

namespace puzzle15 {
namespace {
constexpr const char* PATHS[] = {"/.crosspoint/puzzle15-a.bin", "/.crosspoint/puzzle15-b.bin"};
constexpr uint32_t MAGIC = 0x01353150;  // P15, version 1 on little-endian Sticky.
struct Record {
  uint32_t magic;
  uint32_t generation;
  uint32_t moves;
  uint32_t timeLow;
  uint32_t timeHigh;
  Board board;
  uint32_t undoCell;
  uint32_t crc;
};
static_assert(sizeof(Record) == 44 && offsetof(Record, crc) == 40);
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
    if (!Storage.openFileForRead("P15", PATHS[slot], file) ||
        (file.fileSize64() == sizeof(r) && file.read(&r, sizeof(r)) != sizeof(r))) {
      LOG_ERR("P15", "Cannot read slot %u, disabling writes", slot);
      readable = false;
      continue;
    }
    known[slot] = true;
    const Game candidate{r.board, r.moves, static_cast<uint8_t>(r.undoCell), (uint64_t{r.timeHigh} << 32) | r.timeLow};
    if (file.fileSize64() != sizeof(r) || r.magic != MAGIC || r.crc != checksum(r) || (r.generation & 1U) != slot ||
        r.undoCell > NONE || !candidate.valid()) {
      LOG_ERR("P15", "Invalid save slot %u", slot);
      continue;
    }
    if (found && static_cast<int32_t>(r.generation - generation) <= 0) continue;
    game = candidate;
    generation = r.generation;
    found = true;
  }
  return found;
}

bool Store::save(const Game& game) {
  if (!readable || !game.valid() || !Storage.ensureDirectoryExists("/.crosspoint")) return false;
  Record r{MAGIC,
           generation + 1,
           game.moves,
           static_cast<uint32_t>(game.elapsedMs),
           static_cast<uint32_t>(game.elapsedMs >> 32),
           game.board,
           game.undoCell,
           0};
  r.crc = checksum(r);
  // A failed lookup can look like an absent file. Never truncate a slot we did not open.
  const unsigned slot = r.generation & 1U;
  auto file = Storage.open(PATHS[slot], O_WRONLY | (known[slot] ? O_TRUNC : (O_CREAT | O_EXCL)));
  if (!file) {
    if (!known[slot]) {
      LOG_ERR("P15", "Cannot safely create slot %u, disabling writes", slot);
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
}  // namespace puzzle15
#endif
