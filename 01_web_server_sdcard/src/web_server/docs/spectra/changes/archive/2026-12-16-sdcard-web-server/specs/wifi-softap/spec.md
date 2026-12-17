## Purpose

Provide an open WiFi SoftAP hotspot on the ESP32-S3 so a phone or PC can connect directly to the device without any external network.

## ADDED Requirements

### Requirement: Open SoftAP hotspot at boot

After boot the system SHALL start a WiFi SoftAP with SSID `gcat32s3`, no password (open authentication), channel 1, and a maximum of 1 simultaneous client. The SSID, channel and client limit SHALL be defined as constants at the top of `main/main.c` and passed to the WiFi AP component as settings.

#### Scenario: Hotspot is visible after boot

- **WHEN** the device finishes booting
- **THEN** a WiFi network named `gcat32s3` is visible, requires no password, and operates on channel 1

#### Scenario: Second client is rejected

- **WHEN** one client is already connected and a second device tries to join
- **THEN** the second device cannot connect until the first one disconnects

### Requirement: Default AP address and DHCP

The system SHALL use the ESP-IDF default SoftAP address `192.168.4.1` and SHALL run a DHCP server so a connecting client receives an address automatically.

#### Scenario: Client receives an address

- **WHEN** a device joins `gcat32s3`
- **THEN** it obtains an IP address in the `192.168.4.x` network via DHCP and can reach `192.168.4.1`

### Requirement: Invalid settings are rejected

The WiFi AP component SHALL return `ESP_ERR_INVALID_ARG` when the settings pointer is NULL, the SSID pointer is NULL, the SSID is empty, or the SSID is longer than 32 characters. It SHALL NOT start the hotspot in these cases.

#### Scenario: Empty SSID

- **WHEN** `wifi_ap_start` is called with an empty SSID string
- **THEN** it returns `ESP_ERR_INVALID_ARG` and no hotspot is started

### Requirement: Client connection logging

The system SHALL log a line when a station connects to the hotspot and when it disconnects.

#### Scenario: Station connects

- **WHEN** a device joins the hotspot
- **THEN** the serial log shows a "station connected" line containing the association id
