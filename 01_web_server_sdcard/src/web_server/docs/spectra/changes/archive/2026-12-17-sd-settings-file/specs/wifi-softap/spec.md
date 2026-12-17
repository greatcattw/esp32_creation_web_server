## MODIFIED Requirements

### Requirement: Open SoftAP hotspot at boot

After boot the system SHALL start a WiFi SoftAP with no password (open authentication) and a maximum of 1 simultaneous client. The SSID and channel SHALL be the values resolved by the `device-settings-file` capability: valid values read from `settings.txt` on the SD card, otherwise the defaults SSID `gcat32s3` and channel 1. The default SSID, default channel and the client limit SHALL be defined as constants at the top of `main/main.c`, and the resolved SSID, channel and client limit SHALL be passed to the WiFi AP component as settings.

#### Scenario: Hotspot is visible after boot without a settings file

- **WHEN** the device finishes booting and the SD card has no `settings.txt`
- **THEN** a WiFi network named `gcat32s3` is visible, requires no password, and operates on channel 1

#### Scenario: Hotspot uses values from the settings file

- **WHEN** the device finishes booting and `settings.txt` contains the lines `MyDevice` and `6`
- **THEN** a WiFi network named `MyDevice` is visible, requires no password, and operates on channel 6

#### Scenario: Second client is rejected

- **WHEN** one client is already connected and a second device tries to join
- **THEN** the second device cannot connect until the first one disconnects
