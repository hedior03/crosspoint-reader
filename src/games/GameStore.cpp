#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <CredentialIntegrity.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstddef>

#include "GameStore.h"

namespace game2048 {
namespace {
constexpr const char* PATHS[] = {"/.crosspoint/2048-a.bin", "/.crosspoint/2048-b.bin"};
constexpr uint32_t MAGIC = 0x01344753;  // "SG4" and format version 1.

// Fixed-width little-endian fields on Sticky. Never serialize C++ bool or struct padding.
struct Record {
  uint32_t magic;
  uint32_t generation;
  uint32_t best;
  uint32_t score;
  uint32_t previousScore;
  Board tiles;
  Board previousTiles;
  uint8_t continued;
  uint8_t previousContinued;
  uint8_t canUndo;
  uint8_t reserved;
  uint32_t checksum;
};
static_assert(sizeof(Record) == 60 && offsetof(Record, checksum) == 56);

uint32_t checksum(const Record& record) {
  return credential_integrity::crc32({reinterpret_cast<const char*>(&record), offsetof(Record, checksum)});
}

bool validTurn(const Board& tiles, uint32_t score, uint8_t continued) {
  // A 4x4 board fed by 2s and 4s cannot exceed 2^17. Limit the number of
  // high tiles as well, so a corrupt record cannot overflow a future merge.
  if (continued > 1 || score % 4 || (continued && *std::max_element(tiles.begin(), tiles.end()) < 11)) return false;
  if (std::count(tiles.begin(), tiles.end(), 0) > 14) return false;
  Board sorted = tiles;
  std::sort(sorted.begin(), sorted.end());
  for (size_t i = 0; i < sorted.size(); ++i) {
    if (sorted[i] > i + 2) return false;
  }
  return true;
}

bool valid(const Record& r) {
  if (r.magic != MAGIC || r.checksum != checksum(r) || r.canUndo > 1 || r.reserved || r.best % 4 || r.best > 4194304 ||
      r.score > r.best || r.previousScore > r.score || !validTurn(r.tiles, r.score, r.continued))
    return false;
  if (!r.canUndo) return !r.previousScore && !r.previousContinued && r.previousTiles == Board{};
  return validTurn(r.previousTiles, r.previousScore, r.previousContinued) &&
         Turn{r.previousTiles, r.previousScore, r.previousContinued != 0}.hasMoves();
}
}  // namespace

bool GameStore::load(Game& game) {
  bool found = false;
  for (unsigned slot = 0; slot < 2; ++slot) {
    if (!Storage.exists(PATHS[slot])) continue;
    HalFile file;
    Record r{};
    if (!Storage.openFileForRead("2048", PATHS[slot], file)) {
      LOG_ERR("2048", "Cannot open slot %u, disabling writes", slot);
      readable = false;
      continue;
    }
    const auto size = file.fileSize64();
    if (size == sizeof(r) && file.read(&r, sizeof(r)) != sizeof(r)) {
      LOG_ERR("2048", "Cannot read slot %u, disabling writes", slot);
      readable = false;
      continue;
    }
    known[slot] = true;
    if (size != sizeof(r) || !valid(r) || (r.generation & 1U) != slot) {
      LOG_ERR("2048", "Invalid save slot %u", slot);
      continue;
    }
    if (found && static_cast<int32_t>(r.generation - generation) <= 0) continue;
    generation = r.generation;
    game = {{r.tiles, r.score, r.continued != 0},
            {r.previousTiles, r.previousScore, r.previousContinued != 0},
            r.best,
            r.canUndo != 0,
            false};
    found = true;
  }
  return found;
}

bool GameStore::save(const Game& game) {
  if (!readable || !Storage.ensureDirectoryExists("/.crosspoint")) return false;
  Record r{MAGIC,
           generation + 1,
           game.best,
           game.current.score,
           game.previous.score,
           game.current.tiles,
           game.previous.tiles,
           game.current.continued,
           game.previous.continued,
           game.canUndo,
           0,
           0};
  r.checksum = checksum(r);
  // A failed lookup can look like an absent file. Never truncate a slot we did not open.
  const unsigned slot = r.generation & 1U;
  auto file = Storage.open(PATHS[slot], O_WRONLY | (known[slot] ? O_TRUNC : (O_CREAT | O_EXCL)));
  if (!file) {
    if (!known[slot]) {
      LOG_ERR("2048", "Cannot safely create slot %u, disabling writes", slot);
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
}  // namespace game2048
#endif
