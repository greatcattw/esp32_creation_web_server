# wifi-softap Specification

## Purpose

Provide an open WiFi SoftAP hotspot on the ESP32-S3 so a phone or PC can connect directly to the device without any external network.

## Requirements

### Requirement: Open SoftAP hotspot at boot

After boot the system SHALL start a WiFi SoftAP with no password (open authentication) and a maximum of 1 simultaneous client. The SSID, channel and IP third number SHALL be the values resolved by the `device-settings-file` capability: valid values read from `settings.txt` on the SD card, otherwise the defaults SSID `gcat32s3`, channel 1 and IP third number 4. The default SSID, default channel, default IP third number and the client limit SHALL be defined as constants at the top of `main/main.c`, and the resolved SSID, channel, IP third number and client limit SHALL be passed to the WiFi AP component as settings.

#### Scenario: Hotspot is visible after boot without a settings file

- **WHEN** the device finishes booting and the SD card has no `settings.txt`
- **THEN** a WiFi network named `gcat32s3` is visible, requires no password, and operates on channel 1

#### Scenario: Hotspot uses values from the settings file

- **WHEN** the device finishes booting and `settings.txt` contains the lines `MyDevice`, `6` and `5`
- **THEN** a WiFi network named `MyDevice` is visible, requires no password, and operates on channel 6

#### Scenario: Second client is rejected

- **WHEN** one client is already connected and a second device tries to join
- **THEN** the second device cannot connect until the first one disconnects

---
### Requirement: Default AP address and DHCP

The system SHALL set the SoftAP address to `192.168.<n>.1` with netmask `255.255.255.0` and gateway equal to the AP address, where `<n>` is the IP third number passed in the AP settings (0 to 255). The address SHALL be applied before the WiFi hotspot starts. When `<n>` is the default 4, the address is the ESP-IDF default `192.168.4.1`. The system SHALL run a DHCP server on that network so a connecting client receives an address automatically.

#### Scenario: Client receives an address on the default network

- **WHEN** a device joins `gcat32s3` and no valid IP third number was configured
- **THEN** it obtains an IP address in the `192.168.4.x` network via DHCP and can reach `192.168.4.1`

#### Scenario: Client receives an address on a configured network

- **WHEN** the IP third number is 6 and a device joins the hotspot
- **THEN** it obtains an IP address in the `192.168.6.x` network via DHCP, can reach `192.168.6.1`, and cannot reach `192.168.4.1`

#### Scenario: Address setup fails

- **WHEN** applying the address or restarting the DHCP server returns an error
- **THEN** `wifi_ap_start` returns that error and the hotspot is not started

---
### Requirement: Invalid settings are rejected

The WiFi AP component SHALL return `ESP_ERR_INVALID_ARG` when the settings pointer is NULL, the SSID pointer is NULL, the SSID is empty, or the SSID is longer than 32 characters. It SHALL NOT start the hotspot in these cases.

#### Scenario: Empty SSID

- **WHEN** `wifi_ap_start` is called with an empty SSID string
- **THEN** it returns `ESP_ERR_INVALID_ARG` and no hotspot is started

---
### Requirement: Client connection logging

The system SHALL log a line when a station connects to the hotspot and when it disconnects.

#### Scenario: Station connects

- **WHEN** a device joins the hotspot
- **THEN** the serial log shows a "station connected" line containing the association id
