#pragma once

#include <BoardConfig.h>
#include <esp_partition.h>

#include <string_view>

namespace toolkit {
// Only the stock 16MiB CrossPoint slots from partitions.csv may be overwritten.
// A multiboot layout uses OTA slots for other applications, not update scratch space.
constexpr bool isStandaloneStickySlot(const std::string_view label, uint32_t address, uint32_t size) {
  return size == 0x640000 && ((label == "app0" && address == 0x10000) ||
                            (label == "app1" && address == 0x650000));
}
static_assert(isStandaloneStickySlot("app1", 0x650000, 0x640000));
static_assert(!isStandaloneStickySlot("Seeedash", 0x7e0000, 0x4b0000));
static_assert(!isStandaloneStickySlot("CrossPoint", 0x1a0000, 0x640000));

inline bool canUpdatePartition(const esp_partition_t* partition) {
  if (!partition) return false;
#if FREEINK_DEVICE_STICKY
  return isStandaloneStickySlot(partition->label, partition->address, partition->size);
#else
  return true;
#endif
}
}  // namespace toolkit
