AccessMacroPad-S3

A three-button USB macro pad for the ESP32-S3 with an adjustable tremor filter. It shows up as an ordinary USB keyboard, so the computer needs no driver or app.

Features
Three external buttons, each running a macro of key combos, text and delays
Adjustable hold time and cooldown to filter out accidental presses
Library of up to 24 macros, stored on the device
Offline web UI, only active in configuration mode
Simple USB serial protocol for desktop configurators
Hardware
ESP32-S3 board with a native USB port
Three momentary buttons (large accessibility switches work well)
Button	Connect between
1	GPIO 1 and GND
2	GPIO 2 and GND
3	GPIO 3 and GND

No resistors are needed; the internal pull-ups are used. GPIO 3 is a strapping pin on the ESP32-S3, so check your board's documentation.

Install
Install the Arduino IDE and esp32 by Espressif Systems 3.1 or later in the Boards Manager.
In AccessMacroPad-S3/, copy secrets.example.h to secrets.h and set both passwords.
Select your ESP32-S3 board, set USB Mode to USB-OTG (TinyUSB) and enable USB CDC On Boot.
Upload AccessMacroPad-S3.ino.

The default keyboard layout is US English and must match the computer's layout. For another layout, change KEYBOARD_LAYOUT in the sketch, for example to KeyboardLayout_sv_SE.

Configure
Hold button 1 while plugging in the device.
Connect to the Wi-Fi network AccessMacroPad-S3.
Open http://192.168.4.1 and log in.
When done, unplug and plug in again without holding any button.

Test types the macro into the computer that the pad is plugged into.

Macro syntax

Steps are separated by ;.

Step	Effect
KEY:CTRL+SHIFT+ESC	Press a key combination (max 6 keys)
TEXT:Hello!	Type text
DELAY:400	Wait, 1–5000 ms

Key names: CTRL, SHIFT, ALT, WIN/GUI, ENTER, ESC, TAB, BACKSPACE, DELETE, SPACE, UP, DOWN, LEFT, RIGHT, F1–F12, or a single ASCII character. An unknown key stops the macro. Write \; for a semicolon. A step without a prefix is typed as text.

Serial protocol

115200 baud, one command per line.

LIST returns SLOT|<0-2>|<label>|<command> for each button.
SET|<0-2>|<label>|<command> overwrites the macro assigned to that button. Other buttons using the same macro change too.
Limitations
Only ASCII text; characters such as å, ä and ö are skipped.
Buttons and the web UI do not respond while a macro is running.
Macros are stored unencrypted. Never store passwords in them.
Disclaimer

This is a hobby project, not a certified medical or assistive device. Do not rely on it as your only way to call for help.

License

MIT
