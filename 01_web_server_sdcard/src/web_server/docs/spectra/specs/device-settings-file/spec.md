# device-settings-file Specification

## Purpose

Let an operator configure the SoftAP name and WiFi channel by editing a text file on the SD card, without rebuilding or reflashing the firmware. Invalid or missing values fall back to built-in defaults so the device always boots into a reachable hotspot.

## Requirements

### Requirement: Settings file location and format

At boot, before the WiFi hotspot is started, the system SHALL read the text file `settings.txt` from the root of the mounted SD card (`/sdcard/settings.txt`). Line 1 SHALL be the SSID, line 2 SHALL be the WiFi channel, and line 3 SHALL be the third number of the hotspot IP address. Lines are separated by `\n` or `\r\n`. Trailing `\r`, `\n` and space characters of each line SHALL be removed before the value is checked. A UTF-8 byte order mark at the start of line 1 SHALL be ignored. Lines after line 3 SHALL be ignored. Each line SHALL be read through a bounded buffer; a line that does not fit the buffer SHALL be treated as invalid, and the remainder of that line SHALL be skipped so the next line is still read correctly.

#### Scenario: Valid file is applied

- **WHEN** `settings.txt` contains the three lines `MyDevice`, `6` and `5`
- **THEN** the hotspot starts with SSID `MyDevice` on channel 6 at address `192.168.5.1`

#### Scenario: Windows line endings

- **WHEN** `settings.txt` was saved with `\r\n` line endings and contains `MyDevice`, `6` and `5`
- **THEN** the SSID is exactly `MyDevice` (no trailing `\r`), the channel is 6 and the address is `192.168.5.1`

#### Scenario: Byte order mark

- **WHEN** `settings.txt` starts with a UTF-8 byte order mark followed by `MyDevice`
- **THEN** the SSID is exactly `MyDevice`

#### Scenario: Two-line file from an earlier version

- **WHEN** `settings.txt` contains only the two lines `MyDevice` and `6`
- **THEN** the hotspot uses SSID `MyDevice`, channel 6 and address `192.168.4.1`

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

When `settings.txt` does not exist, cannot be opened, or the SD card failed to mount, the system SHALL use the default SSID `gcat32s3`, the default channel 1 and the default address `192.168.4.1`, and SHALL continue booting normally.

#### Scenario: No settings file

- **WHEN** the SD card is mounted but contains no `settings.txt`
- **THEN** the hotspot uses SSID `gcat32s3`, channel 1 and address `192.168.4.1`

#### Scenario: SD card not mounted

- **WHEN** the SD card mount fails at boot
- **THEN** the hotspot uses SSID `gcat32s3`, channel 1 and address `192.168.4.1`, and the HTTP server still starts

---
### Requirement: Fallback is logged

For each field (SSID, channel, IP) that falls back to its default value, the system SHALL write one serial log line that names the field, the reason (file missing, line missing, empty, too long, not a number, or out of range) and the value actually used. When values are read successfully from the file, the system SHALL log the SSID, channel and full IP address in use.

#### Scenario: Out-of-range channel is logged

- **WHEN** line 2 of `settings.txt` is `99`
- **THEN** the serial log shows a line that names the channel field, states the value is out of range, and shows that channel 1 is used

#### Scenario: Out-of-range IP is logged

- **WHEN** line 3 of `settings.txt` is `256`
- **THEN** the serial log shows a line that names the IP field, states the value is out of range, and shows that `192.168.4.1` is used

---
### Requirement: IP third number validation and fallback

The third number of the hotspot IP address taken from line 3 SHALL be accepted only when, after trailing characters are removed, it consists of decimal digits only and its value is between 0 and 255 inclusive. The hotspot address SHALL be `192.168.<value>.1`. When line 3 is missing, empty, contains any non-digit character, is longer than the line buffer, or its value is outside 0 to 255, the system SHALL use the default value 4 (address `192.168.4.1`) for the address only. The SSID and the channel SHALL NOT be affected by an invalid line 3, and line 3 SHALL NOT be affected by an invalid SSID or channel.

#### Scenario: Valid third number

- **WHEN** line 3 of `settings.txt` is `6`
- **THEN** the hotspot address is `192.168.6.1`

#### Scenario: Third line missing

- **WHEN** `settings.txt` contains only the two lines `MyDevice` and `6`
- **THEN** the hotspot address is `192.168.4.1` and the SSID and channel are still applied

#### Scenario: Third number out of range

- **WHEN** line 3 of `settings.txt` is `256`
- **THEN** the hotspot address is `192.168.4.1` and the system does not stop at boot

##### Example: IP third number boundary cases

| Line 3 | Address used | Notes |
|--------|--------------|-------|
| `0` | `192.168.0.1` | lowest valid |
| `5` | `192.168.5.1` | normal case |
| `05` | `192.168.5.1` | leading zero accepted as decimal |
| `255` | `192.168.255.1` | highest valid |
| `256` | `192.168.4.1` | above range |
| `-1` | `192.168.4.1` | non-digit character |
| `5a` | `192.168.4.1` | non-digit character |
| `` (empty) | `192.168.4.1` | empty |
| `5 ` (trailing space) | `192.168.5.1` | trailing space removed |
| `99999999999999999999` | `192.168.4.1` | out of range, no overflow |
| (no line 3) | `192.168.4.1` | line missing |
