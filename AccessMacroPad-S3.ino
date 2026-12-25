/*
 * AccessMacroPad-S3
 * ESP32-S3 USB-HID macro pad with adjustable tremor filtering.
 * SPDX-License-Identifier: MIT
 *
 * Hold button 1 while plugging in to start configuration mode (Wi-Fi + web UI).
 * Otherwise Wi-Fi stays off.
 */
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <USB.h>
#include <USBHIDKeyboard.h>

#if !__has_include("secrets.h")
#error "Copy secrets.example.h to secrets.h and set your own passwords."
#endif
#include "secrets.h"

static_assert(sizeof(AP_PASS) >= 13, "AP_PASS needs at least 12 characters");
static_assert(sizeof(ADMIN_PASS) >= 13, "ADMIN_PASS needs at least 12 characters");

// Must match the keyboard layout of the computer
#define KEYBOARD_LAYOUT KeyboardLayout_en_US

// ===== Configuration =====
static const char* AP_SSID = "AccessMacroPad-S3";
static const int BTN_COUNT = 3;
static const int BTN_PINS[BTN_COUNT] = {1, 2, 3};  // Button between GPIO and GND
static const unsigned long BOOT_GRACE_MS = 2500;
static const int MAX_LIBRARY = 24;
static const unsigned int MAX_LABEL = 32;
static const unsigned int MAX_CMD = 256;

USBHIDKeyboard Keyboard;
WebServer server(80);
Preferences prefs;

struct MacroItem {
  String label;
  String cmd;
};

MacroItem library[MAX_LIBRARY];
int libraryCount = 0;
int slotIndex[BTN_COUNT] = {0, 1, 2};

unsigned long debounceMs = 180;  // Contact must be stable this long
unsigned long cooldownMs = 500;  // Ignore new presses after a macro

bool lastState[BTN_COUNT];
bool fired[BTN_COUNT];
unsigned long lastChangeMs[BTN_COUNT] = {0, 0, 0};
unsigned long lastFireMs[BTN_COUNT] = {0, 0, 0};
unsigned long bootMs = 0;
bool configMode = false;
String csrfToken;

// ===== Storage (NVS) =====
void loadDefaults() {
  libraryCount = 6;
  library[0] = {"Copy", "KEY:CTRL+C"};
  library[1] = {"Paste", "KEY:CTRL+V"};
  library[2] = {"Need Help", "TEXT:Hi! I need help for a moment."};
  library[3] = {"Lock PC", "KEY:WIN+L"};
  library[4] = {"Switch Window", "KEY:ALT+TAB"};
  library[5] = {"Notepad", "KEY:WIN+R;DELAY:400;TEXT:notepad;KEY:ENTER"};
  for (int s = 0; s < BTN_COUNT; s++) slotIndex[s] = s;
}

void saveData() {
  prefs.begin("amacro", false);
  prefs.putInt("cnt", libraryCount);
  for (int i = 0; i < libraryCount; i++) {
    prefs.putString(("l" + String(i)).c_str(), library[i].label);
    prefs.putString(("c" + String(i)).c_str(), library[i].cmd);
  }
  for (int s = 0; s < BTN_COUNT; s++) {
    prefs.putInt(("s" + String(s)).c_str(), slotIndex[s]);
  }
  prefs.putULong("deb", debounceMs);
  prefs.putULong("cool", cooldownMs);
  prefs.end();
}

void loadData() {
  prefs.begin("amacro", true);
  debounceMs = prefs.getULong("deb", 180);
  cooldownMs = prefs.getULong("cool", 500);
  int cnt = prefs.getInt("cnt", 0);
  if (cnt <= 0 || cnt > MAX_LIBRARY) {
    prefs.end();
    loadDefaults();
    saveData();
    return;
  }
  libraryCount = cnt;
  for (int i = 0; i < libraryCount; i++) {
    library[i].label = prefs.getString(("l" + String(i)).c_str(), "Macro");
    library[i].cmd   = prefs.getString(("c" + String(i)).c_str(), "TEXT:Hello");
  }
  for (int s = 0; s < BTN_COUNT; s++) {
    int idx = prefs.getInt(("s" + String(s)).c_str(), s);
    slotIndex[s] = (idx >= 0 && idx < libraryCount) ? idx : 0;
  }
  prefs.end();
}

// ===== HID macro execution =====
uint8_t parseKeyName(String name) {
  name.trim();
  name.toUpperCase();
  if (name == "CTRL")      return KEY_LEFT_CTRL;
  if (name == "SHIFT")     return KEY_LEFT_SHIFT;
  if (name == "ALT")       return KEY_LEFT_ALT;
  if (name == "WIN" || name == "GUI") return KEY_LEFT_GUI;
  if (name == "ENTER")     return KEY_RETURN;
  if (name == "ESC")       return KEY_ESC;
  if (name == "TAB")       return KEY_TAB;
  if (name == "BACKSPACE") return KEY_BACKSPACE;
  if (name == "DELETE")    return KEY_DELETE;
  if (name == "SPACE")     return ' ';
  if (name == "UP")        return KEY_UP_ARROW;
  if (name == "DOWN")      return KEY_DOWN_ARROW;
  if (name == "LEFT")      return KEY_LEFT_ARROW;
  if (name == "RIGHT")     return KEY_RIGHT_ARROW;
  if (name.length() >= 2 && name[0] == 'F') {
    int n = name.substring(1).toInt();
    if (n >= 1 && n <= 12 && name == "F" + String(n)) return KEY_F1 + (n - 1);
    return 0;
  }
  if (name.length() == 1 && (uint8_t)name[0] < 128) return (uint8_t)tolower(name[0]);
  return 0;
}

// Presses nothing unless every key in the combo is recognised
bool runKeyCombo(const String& combo) {
  uint8_t keys[6];
  int count = 0;
  int start = 0;
  while (true) {
    int plus = combo.indexOf('+', start);
    String token = (plus == -1) ? combo.substring(start) : combo.substring(start, plus);
    uint8_t key = parseKeyName(token);
    if (key == 0 || count >= 6) return false;
    keys[count++] = key;
    if (plus == -1) break;
    start = plus + 1;
  }
  for (int i = 0; i < count; i++) Keyboard.press(keys[i]);
  delay(45);
  Keyboard.releaseAll();
  return true;
}

void typeText(const String& txt) {
  for (size_t i = 0; i < txt.length(); i++) {
    if ((uint8_t)txt[i] >= 128) continue;  // non-ASCII is not supported
    Keyboard.write(txt[i]);
    delay(18);
  }
}

bool runStep(String step) {
  while (step.length() && isspace((unsigned char)step[0])) step.remove(0, 1);
  if (step.startsWith("KEY:")) return runKeyCombo(step.substring(4));
  if (step.startsWith("DELAY:")) {
    int ms = step.substring(6).toInt();
    if (ms > 0 && ms <= 5000) delay(ms);
    return true;
  }
  typeText(step.startsWith("TEXT:") ? step.substring(5) : step);
  return true;
}

// Steps are separated by ';'. Write '\;' for a literal semicolon.
void runMacroCommand(const String& cmd) {
  if (millis() - bootMs < BOOT_GRACE_MS) return;
  String step;
  for (size_t i = 0; i <= cmd.length(); i++) {
    if (i < cmd.length() && cmd[i] == '\\' && i + 1 < cmd.length() && cmd[i + 1] == ';') {
      step += ';';
      i++;
    } else if (i == cmd.length() || cmd[i] == ';') {
      if (!runStep(step)) return;  // stop on an unknown key
      step = "";
    } else {
      step += cmd[i];
    }
  }
}

void triggerSlot(int slot) {
  int idx = slotIndex[slot];
  if (idx >= 0 && idx < libraryCount) runMacroCommand(library[idx].cmd);
}

// ===== Web UI (configuration mode only) =====
String htmlEscape(const String& s) {
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else if (c == '\'') out += "&#39;";
    else out += c;
  }
  return out;
}

bool requireLogin() {
  if (server.authenticate(ADMIN_USER, ADMIN_PASS)) return true;
  server.requestAuthentication();
  return false;
}

bool guardPost() {
  if (!requireLogin()) return false;
  if (server.arg("csrf") == csrfToken) return true;
  server.send(403, "text/plain", "Invalid token. Reload the page.");
  return false;
}

void redirectHome() {
  server.sendHeader("Location", "/");
  server.send(303);
}

String formStart(const char* action) {
  return "<form method='POST' action='" + String(action) +
         "'><input type='hidden' name='csrf' value='" + csrfToken + "'>";
}

void handleRoot() {
  if (!requireLogin()) return;
  String html = F(
    "<!DOCTYPE html><html lang='en'><head><meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>AccessMacroPad-S3</title><style>"
    "body{font-family:system-ui,sans-serif;background:#121212;color:#f5f5f5;margin:0 auto;padding:18px;max-width:760px}"
    ".card{background:#1e1e1e;border:1px solid #333;border-radius:10px;padding:14px;margin-bottom:14px}"
    "input,select,button{font-size:1rem;padding:10px;border-radius:6px;border:1px solid #444;background:#2a2a2a;color:#fff}"
    "button{background:#0e639c;border:none;font-weight:600}button.del{background:#8b2635}"
    ".row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:8px 0}code{color:#aaa;word-break:break-all}"
    "</style></head><body><h1>AccessMacroPad-S3</h1>");

  html += F("<div class='card'><h2>Buttons</h2>");
  html += formStart("/assign");
  for (int s = 0; s < BTN_COUNT; s++) {
    html += "<div class='row'><label>Button " + String(s + 1) + " (GPIO " + String(BTN_PINS[s]) + ") ";
    html += "<select name='s" + String(s) + "'>";
    for (int i = 0; i < libraryCount; i++) {
      html += "<option value='" + String(i) + "'";
      if (slotIndex[s] == i) html += " selected";
      html += ">" + htmlEscape(library[i].label) + "</option>";
    }
    html += "</select></label></div>";
  }
  html += F("<button>Save mapping</button></form></div>");

  html += F("<div class='card'><h2>Tremor filter</h2>");
  html += formStart("/settings");
  html += "<div class='row'><label>Hold time (ms) <input type='number' name='deb' min='20' max='1000' value='" + String(debounceMs) + "'></label></div>";
  html += "<div class='row'><label>Cooldown (ms) <input type='number' name='cool' min='0' max='5000' value='" + String(cooldownMs) + "'></label></div>";
  html += F("<button>Save</button></form></div>");

  html += F("<div class='card'><h2>Add macro</h2>");
  html += formStart("/add");
  html += F("<div class='row'><input name='label' placeholder='Name' maxlength='32' required></div>"
            "<div class='row'><input name='cmd' placeholder='KEY:CTRL+C or TEXT:Hello!' maxlength='256' required></div>"
            "<button>Add to library</button></form></div>");

  html += F("<div class='card'><h2>Library</h2>");
  for (int i = 0; i < libraryCount; i++) {
    String hidden = "<input type='hidden' name='i' value='" + String(i) + "'>";
    html += "<div class='row'><div style='flex:1'><strong>" + htmlEscape(library[i].label) +
            "</strong><br><code>" + htmlEscape(library[i].cmd) + "</code></div>";
    html += formStart("/test") + hidden + "<button>Test</button></form>";
    html += formStart("/del") + hidden + "<button class='del'>Delete</button></form></div>";
  }
  html += F("</div></body></html>");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html; charset=utf-8", html);
}

// Returns the library index from the request, or -1
int argIndex(const String& name) {
  if (!server.hasArg(name)) return -1;
  int idx = server.arg(name).toInt();
  return (idx >= 0 && idx < libraryCount) ? idx : -1;
}

void handleAssign() {
  if (!guardPost()) return;
  for (int s = 0; s < BTN_COUNT; s++) {
    int idx = argIndex("s" + String(s));
    if (idx >= 0) slotIndex[s] = idx;
  }
  saveData();
  redirectHome();
}

void handleSettings() {
  if (!guardPost()) return;
  if (server.hasArg("deb")) debounceMs = constrain(server.arg("deb").toInt(), 20, 1000);
  if (server.hasArg("cool")) cooldownMs = constrain(server.arg("cool").toInt(), 0, 5000);
  saveData();
  redirectHome();
}

bool validMacro(const String& lbl, const String& cmd) {
  return lbl.length() > 0 && lbl.length() <= MAX_LABEL &&
         cmd.length() > 0 && cmd.length() <= MAX_CMD;
}

void handleAdd() {
  if (!guardPost()) return;
  String lbl = server.arg("label");
  String cmd = server.arg("cmd");
  lbl.trim();
  cmd.trim();
  if (libraryCount < MAX_LIBRARY && validMacro(lbl, cmd)) {
    library[libraryCount++] = {lbl, cmd};
    saveData();
  }
  redirectHome();
}

void handleDelete() {
  if (!guardPost()) return;
  int idx = argIndex("i");
  if (idx >= 0 && libraryCount > 1) {
    for (int i = idx; i < libraryCount - 1; i++) library[i] = library[i + 1];
    libraryCount--;
    for (int s = 0; s < BTN_COUNT; s++) {
      if (slotIndex[s] == idx) slotIndex[s] = 0;
      else if (slotIndex[s] > idx) slotIndex[s]--;
    }
    saveData();
  }
  redirectHome();
}

void handleTest() {
  if (!guardPost()) return;
  int idx = argIndex("i");
  if (idx >= 0) runMacroCommand(library[idx].cmd);
  redirectHome();
}

// ===== USB serial (for desktop configurators) =====
void handleSerialCommand(const String& line) {
  if (line == "LIST") {
    for (int s = 0; s < BTN_COUNT; s++) {
      int idx = slotIndex[s];
      Serial.printf("SLOT|%d|%s|%s\n", s, library[idx].label.c_str(), library[idx].cmd.c_str());
    }
    return;
  }
  if (!line.startsWith("SET|")) return;
  int p1 = line.indexOf('|', 4);
  int p2 = (p1 > 0) ? line.indexOf('|', p1 + 1) : -1;
  if (p1 < 0 || p2 < 0) return;
  int slot = line.substring(4, p1).toInt();
  if (slot < 0 || slot >= BTN_COUNT) return;
  String lbl = line.substring(p1 + 1, p2);
  String cmd = line.substring(p2 + 1);
  if (!validMacro(lbl, cmd)) return;
  library[slotIndex[slot]] = {lbl, cmd};
  saveData();
  Serial.printf("OK SAVED %d\n", slot);
}

void setup() {
  Serial.begin(115200);
  bootMs = millis();

  for (int i = 0; i < BTN_COUNT; i++) pinMode(BTN_PINS[i], INPUT_PULLUP);
  delay(50);
  for (int i = 0; i < BTN_COUNT; i++) {
    lastState[i] = digitalRead(BTN_PINS[i]);
    fired[i] = (lastState[i] == LOW);  // a button held at boot never fires
  }
  configMode = (lastState[0] == LOW);

  loadData();
  Keyboard.begin(KEYBOARD_LAYOUT);
  USB.begin();

  if (!configMode) {
    WiFi.mode(WIFI_OFF);
    return;
  }
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  char buf[33];
  snprintf(buf, sizeof(buf), "%08lx%08lx%08lx%08lx",
           (unsigned long)esp_random(), (unsigned long)esp_random(),
           (unsigned long)esp_random(), (unsigned long)esp_random());
  csrfToken = buf;

  server.on("/", HTTP_GET, handleRoot);
  server.on("/assign", HTTP_POST, handleAssign);
  server.on("/settings", HTTP_POST, handleSettings);
  server.on("/add", HTTP_POST, handleAdd);
  server.on("/del", HTTP_POST, handleDelete);
  server.on("/test", HTTP_POST, handleTest);
  server.begin();
}

void loop() {
  if (configMode) server.handleClient();

  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    handleSerialCommand(line);
  }

  for (int i = 0; i < BTN_COUNT; i++) {
    unsigned long now = millis();  // fresh: a macro may have blocked
    bool reading = digitalRead(BTN_PINS[i]);
    if (reading != lastState[i]) {
      lastChangeMs[i] = now;
      lastState[i] = reading;
    }
    if (now - lastChangeMs[i] <= debounceMs) continue;
    if (reading == HIGH) {
      fired[i] = false;
    } else if (!fired[i]) {
      fired[i] = true;
      if (now - lastFireMs[i] >= cooldownMs) {
        triggerSlot(i);
        lastFireMs[i] = millis();
      }
    }
  }
}
