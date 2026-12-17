## Purpose

Let an operator configure the SoftAP name and WiFi channel by editing a text file on the SD card, without rebuilding or reflashing the firmware. Invalid or missing values fall back to built-in defaults so the device always boots into a reachable hotspot.

## ADDED Requirements

### Requirement: Settings file location and format

At boot, before the WiFi hotspot is started, the system SHALL read the text file `settings.txt` from the root of the mounted SD card (`/sdcard/settings.txt`). Line 1 SHALL be the SSID and line 2 SHALL be the WiFi channel. Lines are separated by `\n` or `\r\n`. Trailing `\r`, `\n` and space characters of each line SHALL be removed before the value is checked. A UTF-8 byte order mark at the start of line 1 SHALL be ignored. Lines after line 2 SHALL be ignored. Each line SHALL be read through a bounded buffer; a line that does not fit the buffer SHALL be treated as invalid, and the remainder of that line SHALL be skipped so the next line is still read correctly.

#### Scenario: Valid file is applied

- **WHEN** `settings.txt` contains the two lines `MyDevice` and `6`
- **THEN** the hotspot starts with SSID `MyDevice` on channel 6

#### Scenario: Windows line endings

- **WHEN** `settings.txt` was saved with `\r\n` line endings and contains `MyDevice` and `6`
- **THEN** the SSID is exactly `MyDevice` (no trailing `\r`) and the channel is 6

#### Scenario: Byte order mark

- **WHEN** `settings.txt` starts with a UTF-8 byte order mark followed by `MyDevice`
- **THEN** the SSID is exactly `MyDevice`

---
### Requirement: SSID validation and fallback

The SSID taken from line 1 SHALL be accepted only when, after trailing characters are removed, it is 1 to 32 bytes long. When line 1 is missing, empty after trimming, or longer than 32 bytes, the system SHALL use the default SSID `gcat32s3` for the SSID only. The channel SHALL NOT be affected by an invalid SSID.

#### Scenario: Empty first line

- **WHEN** line 1 of `settings.txt` is empty and line 2 is `6`
- **THEN** the hotspot uses SSID `gcat32s3` and channel 6

#### Scenario: SSID too long

- **WHEN** line 1 is 33 bytes long and line 2 is `6`
- **THEN** the hotspot uses SSID `gcat32s3` and channel 6, and the system does not stop at boot

##### Example: SSID boundary cases

| Line 1 | SSID used | Notes |
|--------|-----------|-------|
| `` (empty) | `gcat32s3` | empty after trimming |
| `   ` (spaces only) | `gcat32s3` | empty after trimming |
| `A` | `A` | shortest valid |
| 32-byte string | the 32-byte string | longest valid |
| 33-byte string | `gcat32s3` | too long |
| (no line 1, empty file) | `gcat32s3` | line missing |

---
### Requirement: Channel validation and fallback

The channel taken from line 2 SHALL be accepted only when, after trailing characters are removed, it consists of decimal digits only and its value is between 1 and 13 inclusive. When line 2 is missing, empty, contains any non-digit character, or its value is outside 1 to 13, the system SHALL use the default channel 1 for the channel only. The SSID SHALL NOT be affected by an invalid channel.

#### Scenario: Channel out of range

- **WHEN** line 1 is `MyDevice` and line 2 is `99`
- **THEN** the hotspot uses SSID `MyDevice` and channel 1

#### Scenario: Second line missing

- **WHEN** `settings.txt` contains only the single line `MyDevice`
- **THEN** the hotspot uses SSID `MyDevice` and channel 1

##### Example: channel boundary cases

| Line 2 | Channel used | Notes |
|--------|--------------|-------|
| `1` | 1 | lowest valid |
| `13` | 13 | highest valid |
| `0` | 1 | below range |
| `14` | 1 | above range |
| `6abc` | 1 | non-digit characters |
| `-3` | 1 | non-digit character |
| `` (empty) | 1 | empty |
| `6 ` (trailing space) | 6 | trailing space removed |

---
### Requirement: Missing settings file uses defaults

When `settings.txt` does not exist, cannot be opened, or the SD card failed to mount, the system SHALL use the default SSID `gcat32s3` and the default channel 1, and SHALL continue booting normally.

#### Scenario: No settings file

- **WHEN** the SD card is mounted but contains no `settings.txt`
- **THEN** the hotspot uses SSID `gcat32s3` and channel 1

#### Scenario: SD card not mounted

- **WHEN** the SD card mount fails at boot
- **THEN** the hotspot uses SSID `gcat32s3` and channel 1, and the HTTP server still starts

---
### Requirement: Fallback is logged

For each field (SSID, channel) that falls back to its default value, the system SHALL write one serial log line that names the field, the reason (file missing, line missing, empty, too long, not a number, or out of range) and the value actually used. When values are read successfully from the file, the system SHALL log the SSID and channel in use.

#### Scenario: Out-of-range channel is logged

- **WHEN** line 2 of `settings.txt` is `99`
- **THEN** the serial log shows a line that names the channel field, states the value is out of range, and shows that channel 1 is used
