# Sticky multiboot: inspected 2026-12-23

The connected Sticky reported ESP32-S3 rev 0.2, 8 MiB PSRAM, 32 MiB flash.
Secure Boot and flash encryption were disabled. The existing partition table was read over USB; no firmware was written or erased.

| Partition | Type | Start | Size |
|---|---|---:|---:|
| nvs | data/nvs | 0x9000 | 20 KiB |
| otadata | data/ota | 0xe000 | 8 KiB |
| app0 (Launcher) | app/test | 0x10000 | 1536 KiB |
| coredump | data/coredump | 0x190000 | 64 KiB |
| CrossPoint | app/ota_0 | 0x1a0000 | 6400 KiB |
| Seeedash (original Seeed demo, owner identified) | app/ota_1 | 0x7e0000 | 4800 KiB |
| sys_storage | data/littlefs | 0xc90000 | 9408 KiB |
| usr_storage | data/littlefs | 0x15c0000 | 10 MiB |

Only 256 KiB remains after the final partition, so increasing either app would require moving or shrinking data partitions. The 5,248,528-byte local build currently fits the CrossPoint slot with about 1.24 MiB spare. The order already matches the owner’s desired Launcher, CrossPoint, Seeed demo. Do not repartition.

## Safety before any future firmware installation

- User explicitly requested no flashing. Keep the live device unchanged. The partition/bootloader read succeeded; a full backup attempt at 921600 baud failed with serial corruption. No complete flash backup exists from this session.
- CrossPoint uses esp_ota_get_next_update_partition in src/network/OtaUpdater.cpp, src/activities/settings/SdFirmwareUpdateActivity.cpp, src/network/FirmwareFlasher.cpp and the SDK RecoveryBoot flasher. On this layout, that can select the Seeed demo slot. This downstream build hides OTA and SD firmware updates on the inspected layout and rejects it in both application flashers. SDK recovery is unchanged and can still overwrite the demo. Do not use recovery to update this device.
- The upstream project defaults to a 16 MiB standalone flash layout with two OTA slots and SPIFFS; it is not the installed 32 MiB table. Do not use default PlatformIO upload or merged firmware; use an explicitly verified app-only target after owner approval and a validated full backup. Confirm flash size/config compatibility and data partition assumptions first.
- To expand later, measure actual app image sizes and LittleFS usage; never infer safe reclaimable space from partition capacity alone.

## 2026-12-23: app-only test installation

The owner subsequently explicitly authorised flashing the CrossPoint slot (retaining other firmware and storage). A complete 6,553,600-byte backup of original CrossPoint 2.0.0 was acquired at 230400 baud, saved read-only under `.pio/device-inspection-20261223/slot-backup/`, with SHA-256 recorded. Original app checksum and embedded validation hash were valid. The live table and first app block matched the backup immediately before writing.

The guarded 2.1.0 Sticky test build (5,265,456 bytes, SHA-256 `a70507671433ebbf8af34e8061e9133ccf77007388e45c182f5a9a1c1a1d27e5`) was written only at `0x1a0000`; the erase end was `0x6a6000` exclusive, below Seeedash at `0x7e0000`. Esptool confirmed the written hash and hard-reset normally. No bootloader, partition table, OTA metadata, other app partition or storage writes were requested. The updater guard rejects non-stock layouts. Hardware boot and Quick Note recording validation remain to be performed by the owner. The backup is private and has not been uploaded.

## 2026-12-23: Home Toolkit revision

The owner requested a further app-only flash to make Toolkit a top-level Home item, remove the stock page-turner shortcut from our Toolkit, and keep Quick Note. The pinned build succeeded; immutable image `.pio/artifacts/sticky-home-toolkit-20261223.bin` is 5,265,536 bytes, SHA-256 `f5e86390f84345dcdf5b2cdc11181dab92f1c9c4b14949726f74df619556925f`. Live table and the current 2.1.0 app header matched before write. Esptool wrote only the CrossPoint app at `0x1a0000` and verified its hash, then hard-reset. Original 2.0.0 rollback backup retained and digest checked. No other partitions were written. The separate experimental HID peripheral prototype was not included, and has not been flashed.

## 2026-12-28 — migrated Sticky layout

The earlier eight-entry table above is historical. The verified migration removed
the Seeedash, sys_storage and usr_storage entries. Their contents were left in
place. The five retained entries are unchanged.

| Partition | Type | Start | Size |
|---|---|---:|---:|
| nvs | data/nvs | 0x9000 | 20 KiB |
| otadata | data/ota | 0xe000 | 8 KiB |
| app0 (Launcher) | app/test | 0x10000 | 1536 KiB |
| coredump | data/coredump | 0x190000 | 64 KiB |
| CrossPoint | app/ota_0 | 0x1a0000 | 6400 KiB |

The 32 MiB device now has 24.125 MiB unallocated from `0x7e0000`, including
23.875 MiB released by removing those entries. The full 4096-byte table sector
at `0x8000` read back with SHA-256 `e703f624cb0ffd32fe9c80effbb96dfca724285a55da99b18d30c2f8fa66c81b`.
Both preserved OTA records selected CrossPoint. The verified private rollback
copy covers the first 13 MiB, including the original table and all app slots.
It does not cover the full filesystems.

The migration installed development build `8ae1aa8d`, 5,357,584 bytes,
SHA-256 `26d62c8555c3957e3878185179c75f0ee5c9f78f892709eff9a7143120125f66`.
The device verified the image digest and nine sampled sectors. Boot logs
reported CrossPoint startup, display and fonts. A read-only state query reached
the game command handler.

For later updates verify the live table and rollback image first. Only the
CrossPoint app slot is an update target. Keep the Launcher, table, support
partitions and unallocated space intact. Do not use the standalone partition
table, merged image, default upload, OTA or SD updater on this device.
