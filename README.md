# AccessMacroPad-S3

An offline, privacy-first **ESP32-S3 USB HID macro pad** designed as an accessible assistive input device for people with disabilities and stroke recovery. Connect large external switches or push buttons to trigger shortcuts, text phrases, or multi-step macros—and manage them through a built-in local web UI with zero cloud dependencies.

## Features
- **Plug-and-play USB HID keyboard** (`USBHIDKeyboard`) — no drivers required on Windows, macOS, or Linux.
- **Built-in Web UI (`http://192.168.4.1`)** — connect to the ESP32-S3 local Wi-Fi AP (`AccessMacroPad-S3` / `macro1234`) to add, delete, test, and assign macros to physical buttons.
- **Assistive ergonomics** — configurable tremor debounce (`180 ms`) and boot grace window (`2500 ms`) to prevent accidental triggers.
- **Multi-step macro engine** — supports `TEXT:...`, `KEY:CTRL+C`, `DELAY:400`, and semicolon-chained sequences.
- **Persistent storage** — saves the macro library and button assignments in NVS (`Preferences`).
- **Optional USB Serial control** — supports `SET|<slot>|<label>|<cmd>` and `LIST` for integration with local desktop configurators such as `macro_manager.py`.

## Wiring (External Buttons / Accessibility Switches)
Connect each momentary switch between its GPIO pin and `GND` (internal `INPUT_PULLUP` is enabled):
- **Button 1:** `GPIO 1` -> `GND`
- **Button 2:** `GPIO 2` -> `GND`
- **Button 3:** `GPIO 3` -> `GND`

## Macro Syntax
- `TEXT:Hi! I need help for a moment.` — types text directly.
- `KEY:CTRL+C` — sends a key combination (`CTRL`, `SHIFT`, `ALT`, `WIN`/`GUI`, `ENTER`, `ESC`, `TAB`, `BACKSPACE`, `DELETE`, `SPACE`, `UP`/`DOWN`/`LEFT`/`RIGHT`, or single characters).
- `DELAY:400` — pauses in milliseconds (1–5000 ms).
- Chain steps with `;`: `KEY:WIN+R;DELAY:400;TEXT:notepad;KEY:ENTER`

## Quick Start (Arduino IDE)
1. Select **ESP32S3 Dev Module** (enable **USB CDC On Boot** / **USB Mode: USB-OTG (TinyUSB)** depending on your board).
2. Flash `AccessMacroPad_S3.ino`.
3. Connect to Wi-Fi network **`AccessMacroPad-S3`** (password: `macro1234`).
4. Open `http://192.168.4.1` in any browser to configure your buttons and macros.

## License
MIT
