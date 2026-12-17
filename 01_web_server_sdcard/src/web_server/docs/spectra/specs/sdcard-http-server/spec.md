# sdcard-http-server Specification

## Purpose

Serve static files stored on the SD card to a browser over HTTP, so the web page content can be changed by editing files on the card instead of reflashing firmware.

## Requirements

### Requirement: HTTP server on port 80

The system SHALL start an HTTP server on port 80 that answers GET requests. The port number SHALL be a constant defined in `main/main.c`.

#### Scenario: Browser reaches the server

- **WHEN** a client connected to the hotspot opens `http://192.168.4.1/`
- **THEN** the server responds on port 80

---
### Requirement: Root maps to index.html

A request for `/` SHALL return the contents of `/sdcard/index.html`.

#### Scenario: Open the root page

- **WHEN** the browser requests `/` and `/sdcard/index.html` exists
- **THEN** the response body equals the file contents and the content type is `text/html`

---
### Requirement: Files are served by request path

A request for `/<name>` SHALL return the contents of `/sdcard/<name>` when that file exists. A query string after `?` SHALL be ignored when locating the file.

#### Scenario: Page loads its image

- **WHEN** the browser renders `index.html` containing `<img src="1.jpg">` and requests `/1.jpg`
- **THEN** the response body equals `/sdcard/1.jpg` and the image is displayed

#### Scenario: Query string is ignored

- **WHEN** the browser requests `/1.jpg?v=2`
- **THEN** the server returns `/sdcard/1.jpg`

---
### Requirement: Content type by file extension

The server SHALL set the response content type from the file extension, case-insensitively, and SHALL use `application/octet-stream` for unknown extensions.

##### Example: extension mapping

| Request | Content type |
|---------|--------------|
| `/index.html` | `text/html` |
| `/a.css` | `text/css` |
| `/a.js` | `application/javascript` |
| `/1.jpg` or `/1.JPEG` | `image/jpeg` |
| `/a.png` | `image/png` |
| `/a.gif` | `image/gif` |
| `/a.ico` | `image/x-icon` |
| `/a.txt` | `text/plain` |
| `/a.bin` | `application/octet-stream` |

#### Scenario: JPEG content type

- **WHEN** the browser requests `/1.jpg`
- **THEN** the response content type is `image/jpeg`

---
### Requirement: Chunked file transfer

The server SHALL read and send files in chunks of 1024 bytes, so a file of any size can be served without loading it fully into memory.

#### Scenario: File larger than one chunk

- **WHEN** a file larger than 1024 bytes is requested
- **THEN** the complete file is delivered to the client intact

---
### Requirement: Missing or unsafe paths return 404

The server SHALL return `404 Not Found` when the file does not exist, when the request path contains `..`, when the path does not start with `/`, when the path is empty, or when the path (without query string) is 128 characters or longer. It SHALL NOT read any file outside `/sdcard` in these cases.

#### Scenario: File does not exist

- **WHEN** the browser requests `/missing.html`
- **THEN** the server returns 404 and logs the path that was not found

#### Scenario: Path traversal attempt

- **WHEN** a client requests a path containing `..`
- **THEN** the server returns 404 and no file is opened

---
### Requirement: Out-of-memory returns 500

If the transfer buffer cannot be allocated, the server SHALL return `500 Internal Server Error`.

#### Scenario: Buffer allocation fails

- **WHEN** allocating the 1024-byte transfer buffer fails while serving a file
- **THEN** the server closes the file and returns a 500 response
