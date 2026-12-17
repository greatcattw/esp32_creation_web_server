# sdcard-storage Specification

## Purpose

Mount a FAT-formatted SD card over the SPI interface so other components can read its files through the standard file API.

## Requirements

### Requirement: SPI wiring and mount point

The system SHALL access the SD card through SPI2_HOST with CS on GPIO10, MOSI on GPIO11, SCLK on GPIO12 and MISO on GPIO13, and SHALL mount the FAT filesystem at `/sdcard`.

#### Scenario: Card mounts successfully

- **WHEN** a FAT-formatted SD card is inserted and the system boots
- **THEN** the mount succeeds, files are reachable under `/sdcard`, and the serial log shows the card name

---
### Requirement: Mount failure never formats the card

If mounting fails, the system SHALL NOT format the card or modify its contents, and SHALL release the SPI bus.

#### Scenario: Unformatted or unreadable card

- **WHEN** the card cannot be mounted
- **THEN** `sdcard_mount` returns an error, the card contents are untouched, and the SPI bus is freed

---
### Requirement: Mount failure does not stop the system

If the SD card cannot be mounted at boot, the system SHALL log the error and SHALL continue starting the WiFi hotspot and the HTTP server.

#### Scenario: Boot without a card

- **WHEN** the system boots with no SD card inserted
- **THEN** the serial log shows a mount failure, the hotspot and HTTP server still start, and every file request returns 404

---
### Requirement: Configurable SPI clock

The SPI clock used after card initialisation SHALL be set by the Kconfig option `SDCARD_SPI_FREQ_KHZ`, with a default of 20000 kHz and an allowed range of 400 to 20000 kHz.

#### Scenario: Lower clock for unreliable wiring

- **WHEN** the option is set to 10000 and the firmware is rebuilt
- **THEN** the card is accessed at a maximum SPI clock of 10000 kHz
