/* =====================================================================
   NEBULA AI Chat  v3.2  --  ESP32-2432S028 (No "R")
   Created by Mykola Shatokhin
   Model: openai/gpt-oss-20b (Groq)
   ===================================================================== */

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <time.h>
#include <vector>
#include <algorithm>
#include <math.h>
#include <new>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "NebulaGlyphs.h"
#include "NebulaTrust.h"
#include "NebulaTheme.h"

#define APP_VERSION "v3.2"

// =====================================================================
//  Enter your new Groq API key here before uploading.
// =====================================================================
static const char* const API_KEY = ""; // <--- ВСТАВЬТЕ НОВЫЙ КЛЮЧ

// =====================================================================
//  МОДЕЛЬ (По запросу: openai/gpt-oss-20b)
// =====================================================================
struct ModelOpt { const char* name; const char* slug; };
ModelOpt MODELS[] = {
  { "GPT-OSS 20B",   "openai/gpt-oss-20b" }
};
const int MODEL_COUNT = sizeof(MODELS) / sizeof(MODELS[0]);

// =====================================================================
//  ЛИЧНОСТЬ (NEBULA AI)
// =====================================================================
struct Persona { const char* name; const char* prompt; };
Persona PERSONAS[] = {
  { "NEBULA AI",   "You are NEBULA AI, a helpful and smart assistant created by Mykola Shatokhin. Answer clearly, correctly and concisely. If asked who you are, state your name and creator." },
  { "Short",       "Answer very briefly and directly. No unnecessary explanation." },
  { "Teacher",     "Explain patiently and clearly like a teacher, with simple examples." },
  { "Coder",       "You are a software assistant. Give short code examples and technical explanations." },
};
const int PERSONA_COUNT = sizeof(PERSONAS) / sizeof(PERSONAS[0]);

// =====================================================================
//  ЯЗЫКИ
// =====================================================================
struct Lang { const char* name; const char* directive; };
Lang LANGS[] = {
  { "English",  "Always respond ONLY in English." },
  { "Russian",  "Always respond ONLY in Russian using Cyrillic script." },
  { "Ukrainian", "Always respond ONLY in Ukrainian using Cyrillic script." },
};
const int LANG_COUNT = sizeof(LANGS) / sizeof(LANGS[0]);

// =====================================================================
//  НАСТРОЙКИ
// =====================================================================
static const char* API_URL = "https://api.groq.com/openai/v1/chat/completions";
static const int   MAX_TOKENS      = 900;
static const int   API_HISTORY     = 6;
static const int   HTTP_TIMEOUT_MS = 30000;

#define TFT_INVERT_COLORS false
#define SCREEN_ROTATION   1     // Landscape

// --- КАЛИБРОВКА ---
#define TOUCH_MIN_X 200
#define TOUCH_MAX_X 3900
#define TOUCH_MIN_Y 200
#define TOUCH_MAX_Y 3900

// --- ПИНЫ ТАЧА ---
#define XPT2046_IRQ  36
#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK  25
#define XPT2046_CS   33

// --- RGB LED ---
#define LED_R 4
#define LED_G 16
#define LED_B 17

#define SCR_W 320
#define SCR_H 240

// =====================================================================
//  ЦВЕТА
// =====================================================================
int selectedTheme = DEFAULT_THEME;
#define C_BG (THEMES[selectedTheme].bg)
#define C_HEADER (THEMES[selectedTheme].header)
#define C_ACCENT (THEMES[selectedTheme].accent)
#define C_ACCENT2 (THEMES[selectedTheme].accent2)
#define C_USER_BUB (THEMES[selectedTheme].userBubble)
#define C_AI_BUB (THEMES[selectedTheme].aiBubble)
#define C_ERR_BUB (THEMES[selectedTheme].errorBubble)
#define C_TEXT (THEMES[selectedTheme].text)
#define C_DIM (THEMES[selectedTheme].dim)
#define C_KEY (THEMES[selectedTheme].key)
#define C_KEY_HI (THEMES[selectedTheme].keyHi)
#define C_KEY_SP (THEMES[selectedTheme].keySpecial)
#define C_FIELD (THEMES[selectedTheme].field)
#define C_SEL (THEMES[selectedTheme].selected)
#define C_GREEN (THEMES[selectedTheme].green)
#define C_RED (THEMES[selectedTheme].red)
#define C_LINE (THEMES[selectedTheme].line)
#define C_CORE (THEMES[selectedTheme].core)
#define C_ON_ACCENT (THEMES[selectedTheme].onAccent)

// =====================================================================
//  ОБЪЕКТЫ
// =====================================================================
TFT_eSPI tft = TFT_eSPI();
#ifdef USE_HSPI_PORT
SPIClass touchSPI(VSPI);  // TFT uses HSPI; touch must use the other bus.
#else
SPIClass touchSPI(HSPI);  // TFT uses VSPI (default).
#endif
XPT2046_Touchscreen ts(XPT2046_CS, XPT2046_IRQ);
Preferences prefs;

// =====================================================================
//  СОСТОЯНИЯ
// =====================================================================
enum AppState { ST_WIFI_LIST, ST_KEYBOARD, ST_CONNECTING, ST_CHAT, ST_SETTINGS, ST_MODEL, ST_THINKING, ST_THEME };
AppState state = ST_WIFI_LIST;
bool needRedraw = true;

enum KbTarget { KT_WIFI_PASS, KT_CHAT };
KbTarget kbTarget = KT_CHAT;
enum KbLayer { L_LOWER, L_UPPER, L_SYM, L_SYM2 };
int kbLang = 0;
bool revealSecret = false;
TFT_eSprite coreSprite = TFT_eSprite(&tft);
bool coreSpriteReady = false;
QueueHandle_t answerQueue = nullptr;
unsigned long thinkingSince = 0, lastCoreFrame = 0;
KbLayer kbLayer = L_LOWER;

// =====================================================================
//  ГЛОБАЛЬНЫЕ ДАННЫЕ
// =====================================================================
String inputText = "";
String wifiSSID  = "";
String wifiPass  = "";
int    selModel  = 0;
int    selPersona = 0;
int    selLang   = 0;
int    brightness = 210;
String lastUsed  = "";

enum Role { R_USER, R_AI, R_ERR };
struct Msg { Role role; String text; };
std::vector<Msg> messages;
const size_t MAX_MESSAGES = 30;

struct Net { String ssid; int rssi; bool secure; };
std::vector<Net> nets;
int wifiPage = 0;
const int NETS_PER_PAGE = 5;
int modelPage = 0;
const int MODELS_PER_PAGE = 5;

int chatScroll = 0;
int chatContentH = 0;

bool   sendPending = false;


struct Touch { bool down; int x; int y; };
struct KeyBox { int x, y, w, h; String label; String value; int special; };
std::vector<KeyBox> keys;

const int KB_TOP = 48;
const int ROW_H  = 48;
const int KGAP   = 2;
const char* rowsLower[3] = { "qwertyuiop", "asdfghjkl", "zxcvbnm" };
const char* rowsUpper[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };


const int CHAT_HEADER_H = 36;
const int CHAT_INPUT_H  = 40;
const int QUICK_H       = 26;
const int QUICK_Y       = SCR_H - CHAT_INPUT_H - QUICK_H;
const int CHAT_AREA_Y   = CHAT_HEADER_H;
const int CHAT_AREA_H   = SCR_H - CHAT_HEADER_H - CHAT_INPUT_H - QUICK_H;

const char* QUICK_LBL[4] = { "Trans", "Summ", "Fix", "Short" };
const char* QUICK_PRE[4] = {
  "Translate to English: ",
  "Summarize this: ",
  "Fix spelling and grammar: ",
  "Rewrite shorter: "
};

// =====================================================================
//  LED И ЯРКОСТЬ
// =====================================================================
void led(bool r, bool g, bool b) {
  digitalWrite(LED_R, r ? LOW : HIGH);
  digitalWrite(LED_G, g ? LOW : HIGH);
  digitalWrite(LED_B, b ? LOW : HIGH);
}
void applyBrightness() {
#ifdef TFT_BL
  analogWrite(TFT_BL, brightness);
#endif
}

// =====================================================================
//  ВРЕМЯ
// =====================================================================
const char* EN_MON[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
const char* EN_DOW[7]  = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
unsigned long lastClock = 0;

void syncTime() { configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com"); } // UTC+2 (Киев)

String clockStr() {
  struct tm ti;
  if (!getLocalTime(&ti, 50)) return "--:--";
  char b[6]; snprintf(b, sizeof(b), "%02d:%02d", ti.tm_hour, ti.tm_min);
  return String(b);
}
String dateStr() {
  struct tm ti;
  if (!getLocalTime(&ti, 50)) return "";
  return String(EN_DOW[ti.tm_wday]) + " " + String(ti.tm_mday) + " " + String(EN_MON[ti.tm_mon]);
}

String greetingMsg() {
  if (selLang == 1) return "Привет! Я NEBULA AI, созданный Mykola Shatokhin. Чем я могу помочь?";
  if (selLang == 2) return "Привіт! Я NEBULA AI. Чим можу допомогти?";
  return "Hello! I am NEBULA AI, created by Mykola Shatokhin. How can I help you today?";
}

void delLastChar() {
  int n = inputText.length();
  if (n == 0) return;
  int i = n - 1;
  while (i > 0 && ((uint8_t)inputText[i] & 0xC0) == 0x80) i--;
  inputText.remove(i);
}

bool apiKeyOk() {
  String k = API_KEY; k.trim();
  return k.startsWith("gsk_") && k.length() > 20;
}

// =====================================================================
//  ЧТЕНИЕ ТАЧА
// =====================================================================
Touch readTouch() {
  Touch t = {false, 0, 0};
  if (ts.touched()) {
    TS_Point p = ts.getPoint();
    int x = constrain(map(p.x, TOUCH_MIN_X, TOUCH_MAX_X, 0, SCR_W), 0, SCR_W - 1);
    int y = constrain(map(p.y, TOUCH_MIN_Y, TOUCH_MAX_Y, 0, SCR_H), 0, SCR_H - 1);
    t.down = true; t.x = x; t.y = y;
  }
  return t;
}

// UTF-8 rendering for English, Russian and Ukrainian (no external font file).
uint32_t nextCode(const String& str, int& i) {
  uint8_t c = str[i++];
  if (c < 128) return c;
  int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
  if (!n) return '?';
  uint32_t cp = c & (0x7F >> (n + 1));
  while (n--) {
    if (i >= (int)str.length() || ((uint8_t)str[i] & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | ((uint8_t)str[i++] & 63);
  }
  return cp;
}
int glyphIndex(uint32_t cp) {
  if (cp >= 32 && cp <= 126) return cp - 32;
  if (cp >= 0x400 && cp <= 0x45F) return 95 + cp - 0x400;
  if (cp == 0x490 || cp == 0x491) return 191 + cp - 0x490;
  if (cp == 0x2013 || cp == 0x2014) return '-' - 32;
  if (cp == 0x2019 || cp == 0x2018) return 39 - 32;
  if (cp == 0x201C || cp == 0x201D) return 34 - 32;
  return '?' - 32;
}
int uiWidth(const String& str) {
  int w = 0;
  for (int i = 0; i < (int)str.length();) w += pgm_read_byte(&NEB_ADV[glyphIndex(nextCode(str, i))]);
  return w;
}
void uiText(const String& str, int x, int y, uint16_t fg, uint16_t bg) {
  (void)bg;
  tft.startWrite();
  for (int i = 0; i < (int)str.length();) {
    int g = glyphIndex(nextCode(str, i));
    int w = pgm_read_byte(&NEB_ADV[g]);
    // TFT viewport clips each line; no full-screen framebuffer required.
    for (int r = 0; r < 16; r++) {
      uint16_t bits = pgm_read_word(&NEB_BITS[g][r]);
      for (int c = 0; c < w; c++) if (bits & (1u << c)) tft.drawPixel(x + c, y + r, fg);
    }
    x += w;
  }
  tft.endWrite();
}
String fitTail(String value, int width) {
  while (value.length() && uiWidth(value) > width) { int i = 0; nextCode(value, i); value.remove(0, i); }
  return value;
}
// =====================================================================
//  ОТРИСОВКА
// =====================================================================
void drawButton(int x, int y, int w, int h, const String& label,
                uint16_t bg, uint16_t fg, uint8_t font = 2) {
  tft.fillRoundRect(x, y, w, h, 7, bg);
  tft.drawRoundRect(x, y, w, h, 7, bg == C_ACCENT ? C_CORE : C_LINE);
  tft.setTextColor(bg == C_ACCENT ? C_ON_ACCENT : fg, bg);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(label, x + w / 2, y + h / 2, font);
}

std::vector<String> wrapText(const String& raw, int maxW) {
  std::vector<String> lines;
  String line, word;
  auto flush = [&]() {
    if (!word.length()) return;
    String trial = line.length() ? line + " " + word : word;
    if (uiWidth(trial) <= maxW) { line = trial; word = ""; return; }
    if (line.length()) { lines.push_back(line); line = ""; }
    for (int i = 0; i < (int)word.length();) {
      int start = i; nextCode(word, i);
      String ch = word.substring(start, i);
      if (line.length() && uiWidth(line + ch) > maxW) { lines.push_back(line); line = ""; }
      line += ch;
    }
    word = "";
  };
  for (int i = 0; i < (int)raw.length();) {
    int start = i; uint32_t cp = nextCode(raw, i);
    if (cp == '\r') continue;
    if (cp == '\n') { flush(); lines.push_back(line); line = ""; }
    else if (cp == ' ' || cp == '\t') flush();
    else word += raw.substring(start, i);
  }
  flush();
  if (line.length() || lines.empty()) lines.push_back(line);
  return lines;
}

void addMessage(Role r, const String& txt) {
  messages.push_back({r, txt});
  if (messages.size() > MAX_MESSAGES) messages.erase(messages.begin());
}

int rssiBars(int rssi) {
  if (rssi >= -55) return 4;
  if (rssi >= -65) return 3;
  if (rssi >= -75) return 2;
  if (rssi >= -85) return 1;
  return 0;
}
void drawWifiIcon(int x, int y, int bars) {
  for (int i = 0; i < 4; i++) {
    int bh = 3 + i * 3;
    tft.fillRect(x + i * 5, y + 12 - bh, 3, bh, (i < bars) ? C_ACCENT2 : C_DIM);
  }
}

void iconNewChat(int cx, int cy, uint16_t col) {
  tft.fillRoundRect(cx - 7, cy - 2, 14, 4, 2, col);
  tft.fillRoundRect(cx - 2, cy - 7, 4, 14, 2, col);
}
void iconMenu(int cx, int cy, uint16_t col) {
  for (int i = -1; i <= 1; i++) tft.fillRoundRect(cx - 8, cy + i * 5 - 1, 16, 3, 1, col);
}

// =====================================================================
//  ПАМЯТЬ ЧАТА
// =====================================================================
void saveChat() {
  // NVS strings are bounded; keep newest complete messages that fit.
  for (int count = min(10, (int)messages.size()); count >= 0; --count) {
    JsonDocument d; JsonArray arr = d.to<JsonArray>();
    for (int i = (int)messages.size() - count; i < (int)messages.size(); i++) {
      if (messages[i].role == R_ERR) continue;
      JsonObject o = arr.add<JsonObject>();
      o["r"] = messages[i].role == R_USER ? 0 : 1; o["t"] = messages[i].text;
    }
    String data; serializeJson(d, data);
    if (data.length() <= 3900) { prefs.putString("chatlog", data); return; }
  }
}

void loadChat() {
  String s = prefs.getString("chatlog", "");
  if (s.length() < 2) return;
  JsonDocument d;
  if (deserializeJson(d, s)) return;
  for (JsonObject o : d.as<JsonArray>()) {
    Role r = (o["r"].as<int>() == 0) ? R_USER : R_AI;
    messages.push_back({r, o["t"].as<String>()});
  }
}

// =====================================================================
//  ЗАСТАВКА (С ВАШИМ ИМЕНЕМ)
// =====================================================================
template <typename Display> void renderCore(Display& d, int cx, int cy, float t) {
  // Layered glow and orbiting particles: all graphics are drawn on the ESP32.
  for (int r = 54; r >= 24; r -= 3) {
    int v = 54 - r;
    d.fillCircle(cx, cy, r, blend565(C_BG, C_CORE, uint8_t(20 + v*5)));
  }
  float pulse = sinf(t * 2.5f);
  d.drawCircle(cx, cy, 48, C_LINE);
  d.drawCircle(cx, cy, 38 + int(pulse * 3), C_ACCENT);
  d.drawCircle(cx, cy, 26, C_ACCENT2);
  for (int i = 0; i < 16; i++) {
    float a = i * 0.392699f + t * 0.32f;
    int r = 43 + int(3 * sinf(t + i));
    int x = cx + int(cosf(a) * r), y = cy + int(sinf(a) * r);
    float b = a * 1.2f - t * 0.8f;
    int x2 = cx + int(cosf(b) * 19), y2 = cy + int(sinf(b) * 19);
    d.drawLine(x, y, x2, y2, i % 3 ? C_LINE : C_ACCENT);
    d.fillCircle(x, y, i % 4 == 0 ? 3 : 1, i % 3 ? C_CORE : C_ACCENT2);
  }
  for (int i = 0; i < 3; i++) {
    float a = t * (1.2f + i * .3f) + i * 2.094f;
    d.fillCircle(cx + int(cosf(a)*53), cy + int(sinf(a)*53), 3, C_ACCENT2);
  }
  for (int r = 20; r > 0; r -= 2) {
    int v = 20 - r;
    d.fillCircle(cx, cy, r, blend565(C_ACCENT, 0xFFFF, uint8_t(30 + v*11)));
  }
  d.fillCircle(cx-3, cy-4, 4 + int((pulse+1)*1.5f), 0xFFFF);
}
void drawSplash(const String& sub) {
  tft.fillScreen(C_BG);
  renderCore(tft, 160, 72, millis() / 1000.0f);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("NEBULA AI", 160, 144, 4);
  tft.setTextColor(C_DIM, C_BG); tft.drawString("by Mykola Shatokhin", 160, 170, 2);
  tft.setTextColor(C_ACCENT2, C_BG); tft.drawString(String(APP_VERSION) + " / " + sub, 160, 202, 2);
}
void drawThinkingFrame() {
  float t = (millis() - thinkingSince) / 1000.0f;
  if (coreSpriteReady) {
    coreSprite.fillSprite(C_BG); renderCore(coreSprite, 68, 60, t); coreSprite.pushSprite(92, 34);
  } else {
    tft.fillRect(92, 34, 136, 120, C_BG); renderCore(tft, 160, 94, t);
  }
  tft.fillRect(20, 185, 280, 35, C_BG);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_ACCENT2, C_BG);
  tft.drawString("Processing" + String(int(t) % 3 == 0 ? "." : int(t) % 3 == 1 ? ".." : "..."), 160, 195, 2);
  tft.setTextColor(C_DIM, C_BG); tft.drawString(String((millis()-thinkingSince)/1000) + " s  /  Groq", 160, 211, 1);
  tft.fillRoundRect(64, 226, 192, 4, 2, C_LINE);
  tft.fillRoundRect(64 + int((sinf(t*2)+1)*72), 226, 48, 4, 2, C_ACCENT);
}
void drawThinking() {
  tft.fillScreen(C_BG); tft.setTextDatum(MC_DATUM); tft.setTextColor(C_DIM, C_BG);
  tft.drawString("N E U R A L   E N G I N E", 160, 17, 2);
  tft.setTextColor(C_TEXT, C_BG); tft.drawString("NEBULA AI", 160, 170, 4);
  drawThinkingFrame();
}

// =====================================================================
//  WIFI
// =====================================================================
void scanWifi() {
  drawSplash("Scanning...");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  int n = WiFi.scanNetworks();
  nets.clear();
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    Net net; net.ssid = WiFi.SSID(i); net.rssi = WiFi.RSSI(i);
    net.secure = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    nets.push_back(net);
  }
  WiFi.scanDelete();
  std::sort(nets.begin(), nets.end(), [](const Net& a, const Net& b) { return a.rssi > b.rssi; });
  wifiPage = 0;
}

void drawWifiList() {
  tft.fillScreen(C_BG);
  tft.fillRect(0, 0, SCR_W, 28, C_HEADER);
  tft.setTextColor(C_TEXT, C_HEADER);
  tft.setTextDatum(ML_DATUM);
  tft.drawString("WI-FI NETWORKS", 10, 14, 2);
  drawButton(164, 3, 72, 22, "Offline", C_KEY_SP, C_TEXT, 2);
  drawButton(SCR_W - 80, 3, 76, 22, "Refresh", C_ACCENT, C_TEXT, 2);

  if (nets.empty()) {
    tft.setTextColor(C_DIM, C_BG);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("No networks", SCR_W / 2, 120, 4);
    return;
  }
  int totalPages = (nets.size() + NETS_PER_PAGE - 1) / NETS_PER_PAGE;
  int start = wifiPage * NETS_PER_PAGE, rowH = 34, y = 32;
  for (int i = start; i < (int)nets.size() && i < start + NETS_PER_PAGE; i++) {
    tft.fillRoundRect(6, y, SCR_W - 12, rowH - 4, 6, C_KEY);
    tft.setTextColor(C_TEXT, C_KEY);
    tft.setTextDatum(ML_DATUM);
    String name = nets[i].ssid;
    while (uiWidth(name)>220 && name.length()) { int k=name.length()-1; while(k>0 && ((uint8_t)name[k]&0xC0)==0x80) --k; name.remove(k); }
    uiText(name,14,y+7,C_TEXT,C_KEY);
    drawWifiIcon(SCR_W - 62, y + 4, rssiBars(nets[i].rssi));
    if (nets[i].secure) {
      tft.setTextColor(C_DIM, C_KEY);
      tft.drawString("locked", SCR_W - 40, y + (rowH - 4) / 2, 1);
    }
    y += rowH;
  }
  tft.setTextColor(C_DIM, C_BG);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Page " + String(wifiPage + 1) + "/" + String(totalPages), SCR_W / 2, 224, 2);
  if (wifiPage > 0)              drawButton(6, 214, 64, 22, "< Prev", C_KEY_SP, C_TEXT, 1);
  if (wifiPage < totalPages - 1) drawButton(SCR_W - 76, 214, 72, 22, "Next >", C_KEY_SP, C_TEXT, 1);
}

void handleWifiListTouch(int x, int y) {
  if (y < 28 && x > SCR_W - 80) { scanWifi(); needRedraw = true; return; }
  if(y<28 && x>=164 && x<236) { if(messages.empty()) addMessage(R_AI,greetingMsg()); state=ST_CHAT; needRedraw=true; return; }
  int totalPages = nets.empty() ? 1 : (nets.size() + NETS_PER_PAGE - 1) / NETS_PER_PAGE;
  if (y >= 214) {
    if (x < 72 && wifiPage > 0) { wifiPage--; needRedraw = true; return; }
    if (x > SCR_W - 82 && wifiPage < totalPages - 1) { wifiPage++; needRedraw = true; return; }
  }
  int rowH = 34, start = wifiPage * NETS_PER_PAGE;
  for (int i = start; i < (int)nets.size() && i < start + NETS_PER_PAGE; i++) {
    int ry = 32 + (i - start) * rowH;
    if (y >= ry && y < ry + rowH - 4 && x >= 6 && x <= SCR_W - 6) {
      wifiSSID = nets[i].ssid; inputText = "";
      if (!nets[i].secure) { wifiPass = ""; state = ST_CONNECTING; }
      else { kbTarget = KT_WIFI_PASS; kbLayer = L_LOWER; kbLang=0; revealSecret=false; state = ST_KEYBOARD; }
      needRedraw = true; return;
    }
  }
}

// =====================================================================
//  ПОДКЛЮЧЕНИЕ
// =====================================================================
bool connectWifi() {
  led(0, 0, 1);
  drawSplash("Connecting: " + wifiSSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiSSID.c_str(), wifiPass.c_str());
  unsigned long t0 = millis();
  int dots = 0;
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(300);
    dots = (dots + 1) % 4;
    tft.fillRect(0, 204, SCR_W, 24, C_BG);
    String d = ""; for (int i = 0; i < dots; i++) d += " .";
    tft.setTextColor(C_ACCENT, C_BG);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(d, SCR_W / 2, 212, 4);
  }
  led(0, 0, 0);
  if (WiFi.status() == WL_CONNECTED) {
    prefs.putString("ssid", wifiSSID);
    prefs.putString("pass", wifiPass);
    return true;
  }
  return false;
}

// =====================================================================
//  ЭКРАН ЧАТА
// =====================================================================
const int AV = 24;
int bubbleMaxW() { return SCR_W - (AV + 8) - 16; }

int computeChatHeight() {
  int total = 8;
  for (auto& m : messages) {
    std::vector<String> lines = wrapText(m.text, bubbleMaxW() - 14);
    total += (int)lines.size() * 18 + 14 + 8;
  }
  return total;
}

void drawChatHeader() {
  tft.fillRect(0, 0, SCR_W, CHAT_HEADER_H, C_HEADER);
  tft.drawFastHLine(0, CHAT_HEADER_H-1, SCR_W, C_LINE);
  tft.fillCircle(17, 17, 10, C_ACCENT); tft.fillCircle(17,17,5,C_ACCENT2); tft.fillCircle(17,17,2,0xFFFF);
  tft.setTextDatum(TL_DATUM); tft.setTextColor(C_TEXT, C_HEADER); tft.drawString("NEBULA", 34, 4, 2);
  tft.setTextColor(C_DIM, C_HEADER); tft.drawString("GPT-OSS 20B", 34, 21, 1);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_TEXT,C_HEADER); tft.drawString(clockStr(), 160, 17, 2);
  drawWifiIcon(213, 11, WiFi.status() == WL_CONNECTED ? rssiBars(WiFi.RSSI()) : 0);
  tft.fillRoundRect(252, 5, 30, 26, 7, C_KEY); iconNewChat(267,18,C_ACCENT2);
  tft.fillRoundRect(286, 5, 30, 26, 7, C_KEY_SP); iconMenu(301,18,C_TEXT);
}

void drawAvatar(int x, int y, bool user) {
  uint16_t c = user ? C_ACCENT : C_AI_BUB;
  tft.fillCircle(x + AV / 2, y + AV / 2, AV / 2, c);
  tft.setTextColor(user ? C_ON_ACCENT : C_TEXT, c);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(user ? "U" : "AI", x + AV / 2, y + AV / 2, 2);
}

void drawChatArea() {
  chatContentH = computeChatHeight();
  int maxScroll = max(0, chatContentH - CHAT_AREA_H);
  chatScroll = constrain(chatScroll, 0, maxScroll);

  tft.setViewport(0, CHAT_AREA_Y, SCR_W, CHAT_AREA_H);
  tft.fillScreen(C_BG);

  int y = 8 - chatScroll;
  for (auto& m : messages) {
    std::vector<String> lines = wrapText(m.text, bubbleMaxW() - 14);
    int bw = 0;
    for (auto& ln : lines) bw = max(bw, (int)uiWidth(ln));
    bw += 14; if (bw > bubbleMaxW()) bw = bubbleMaxW();
    int bh = (int)lines.size() * 18 + 14;

    if (y + bh > -4 && y < CHAT_AREA_H + 4) {
      bool user = (m.role == R_USER);
      uint16_t bub = user ? C_USER_BUB : (m.role == R_AI) ? C_AI_BUB : C_ERR_BUB;
      int bx, ax;
      if (user) { bx = SCR_W - (AV + 6) - bw; ax = SCR_W - AV - 4; }
      else      { bx = AV + 8;                ax = 4; }
      if (m.role == R_ERR) { bx = AV + 8; ax = 4; }
      drawAvatar(ax, y, user);
      tft.fillRoundRect(bx, y, bw, bh, 8, bub);
      tft.drawRoundRect(bx, y, bw, bh, 8, user ? C_ACCENT : C_LINE);
      tft.setTextColor(C_TEXT, bub);
      tft.setTextDatum(TL_DATUM);
      int ty = y + 7;
      for (auto& ln : lines) { uiText(ln, bx + 7, ty, C_TEXT, bub); ty += 18; }
    }
    y += bh + 8;
  }
  tft.resetViewport();

  if (maxScroll > 0) {
    int barH = max(14, CHAT_AREA_H * CHAT_AREA_H / chatContentH);
    int barY = CHAT_AREA_Y + (CHAT_AREA_H - barH) * chatScroll / maxScroll;
    tft.fillRoundRect(SCR_W - 4, barY, 3, barH, 1, C_ACCENT);
  }
}

void drawChatInput() {
  int y = SCR_H - CHAT_INPUT_H;
  tft.fillRect(0, y, SCR_W, CHAT_INPUT_H, C_HEADER);
  tft.fillRoundRect(8, y + 5, SCR_W - 90, CHAT_INPUT_H - 10, 8, C_FIELD);
  tft.setTextColor(C_DIM, C_FIELD);
  tft.setTextDatum(ML_DATUM);
  tft.drawString("Ask NEBULA anything...", 16, y + CHAT_INPUT_H / 2, 2);
  drawButton(SCR_W - 76, y + 5, 68, CHAT_INPUT_H - 10, "Ask >", C_ACCENT, C_TEXT, 2);
}

void drawQuickBar() {
  tft.fillRect(0, QUICK_Y, SCR_W, QUICK_H, C_BG);
  int gap = 4, bw = (SCR_W - gap * 5) / 4;
  for (int i = 0; i < 4; i++) {
    int bx = gap + i * (bw + gap);
    drawButton(bx, QUICK_Y + 2, bw, QUICK_H - 4, QUICK_LBL[i], C_KEY, C_ACCENT2, 1);
  }
}

void drawChat() {
  tft.fillScreen(C_BG);
  drawChatHeader();
  drawChatArea();
  drawQuickBar();
  drawChatInput();
}

// =====================================================================
//  ВЫБОР МОДЕЛИ (упрощен, так как модель одна)
// =====================================================================
void drawModelList() {
  tft.fillScreen(C_BG);
  tft.fillRect(0, 0, SCR_W, 28, C_HEADER);
  tft.setTextColor(C_TEXT, C_HEADER);
  tft.setTextDatum(ML_DATUM);
  tft.drawString("AI / MODEL", 10, 14, 2);
  drawButton(SCR_W - 72, 3, 68, 22, "< Back", C_ACCENT, C_TEXT, 2);

  int rowH = 34, y = 32;
  for (int i = 0; i < MODEL_COUNT; i++) {
    uint16_t bg = C_SEL;
    tft.fillRoundRect(6, y, SCR_W - 12, rowH - 4, 6, bg);
    tft.setTextColor(C_TEXT, bg);
    tft.setTextDatum(ML_DATUM);
    tft.drawString(MODELS[i].name, 14, y + (rowH - 4) / 2, 2);
    tft.setTextColor(C_ACCENT2, bg);
    tft.setTextDatum(MR_DATUM);
    tft.drawString("Groq", SCR_W - 16, y + (rowH - 4) / 2, 1);
    y += rowH;
  }
}

void handleModelTouch(int x, int y) {
  if (y < 28 && x > SCR_W - 72) { state = ST_CHAT; needRedraw = true; return; }
  if (y >= 32 && y < 32 + 34) { selModel=0; prefs.putInt("model",selModel); state = ST_CHAT; needRedraw = true; return; }
}

// =====================================================================
//  НАСТРОЙКИ
// =====================================================================
void drawSettings() {
  tft.fillScreen(C_BG); tft.fillRect(0,0,320,32,C_HEADER);
  tft.setTextColor(C_TEXT,C_HEADER); tft.setTextDatum(ML_DATUM); tft.drawString("SYSTEM / SETTINGS",10,16,2);
  drawButton(250,4,66,24,"Back",C_KEY_SP,C_TEXT,2);
  tft.setTextDatum(TL_DATUM); tft.setTextColor(C_DIM,C_BG);
  tft.drawString(apiKeyOk() ? "GROQ KEY: SET" : "GROQ KEY: MISSING",10,38,1);
  drawButton(8,54,150,30,"Wi-Fi networks",C_KEY,C_TEXT,2);
  drawButton(162,54,150,30,"AI model",C_KEY,C_ACCENT2,2);
  drawButton(8,90,150,30,String("Mode: ")+PERSONAS[selPersona].name,C_KEY,C_TEXT,2);
  drawButton(162,90,150,30,String("Lang: ")+LANGS[selLang].name,C_KEY,C_TEXT,2);
  tft.setTextDatum(ML_DATUM); tft.setTextColor(C_TEXT,C_BG); tft.drawString("Brightness",14,141,2);
  drawButton(162,126,38,30,"-",C_KEY_SP,C_TEXT,4);
  drawButton(274,126,38,30,"+",C_KEY_SP,C_TEXT,4);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_ACCENT2,C_BG); tft.drawString(String(map(brightness,25,255,0,100))+"%",237,141,2);
  drawButton(8,162,150,32,"Clear chat",C_KEY,C_TEXT,2);
  drawButton(162,162,150,32,"Reset Wi-Fi",C_ERR_BUB,C_TEXT,2);
  drawButton(8,200,304,32,String("Theme: ")+THEMES[selectedTheme].name,C_KEY,C_TEXT,2);
}

void handleSettingsTouch(int x,int y) {
  if (y < 32 && x >= 250) { state=ST_CHAT; needRedraw=true; return; }
  if (y >=54 && y<84) {
    if (x<160) { scanWifi(); state=ST_WIFI_LIST; }
    else { state=ST_MODEL; }
  } else if (y>=90 && y<120) {
    if (x<160) { selPersona=(selPersona+1)%PERSONA_COUNT; prefs.putInt("persona",selPersona); }
    else { selLang=(selLang+1)%LANG_COUNT; prefs.putInt("lang",selLang); }
  } else if (y>=126 && y<156) {
    if (x>=162) { if (x<200) brightness=max(25,brightness-30); else if (x>=274) brightness=min(255,brightness+30); applyBrightness(); prefs.putInt("bright",brightness); }
  } else if (y>=162 && y<194) {
    if (x<160) { messages.clear(); chatScroll=0; prefs.remove("chatlog"); addMessage(R_AI,greetingMsg()); state=ST_CHAT; }
    else { prefs.remove("ssid"); prefs.remove("pass"); wifiSSID=""; wifiPass=""; WiFi.disconnect(true,true); delay(200); scanWifi(); state=ST_WIFI_LIST; }
  } else if (y>=200 && y<232 && x>=8 && x<312) {
    state=ST_THEME;
  }
  needRedraw=true;
}

void drawThemePicker() {
  tft.fillScreen(C_BG); tft.fillRect(0,0,320,32,C_HEADER);
  tft.setTextColor(C_TEXT,C_HEADER); tft.setTextDatum(ML_DATUM);
  tft.drawString("APPEARANCE / THEME",10,16,2);
  drawButton(250,4,66,24,"Back",C_KEY_SP,C_TEXT,2);
  for (int i=0;i<THEME_COUNT;++i) {
    const NebulaTheme& p=THEMES[i];
    int x=8+(i%2)*154, y=42+(i/2)*92;
    tft.fillRoundRect(x,y,150,84,8,p.bg);
    tft.fillRoundRect(x+6,y+6,138,24,5,p.header);
    tft.drawRoundRect(x,y,150,84,8,i==selectedTheme?C_ACCENT2:C_LINE);
    tft.setTextDatum(ML_DATUM); tft.setTextColor(p.text,p.header);
    tft.drawString(p.name,x+12,y+18,2);
    tft.fillRoundRect(x+12,y+38,85,12,4,p.aiBubble);
    tft.drawRoundRect(x+12,y+38,85,12,4,p.line);
    tft.fillRoundRect(x+53,y+55,85,12,4,p.userBubble);
    tft.drawRoundRect(x+53,y+55,85,12,4,p.accent);
    tft.fillCircle(x+130,y+18,5,p.accent);
    if(i==selectedTheme) { tft.drawCircle(x+130,y+18,7,p.accent2); }
  }
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_DIM,C_BG);
  tft.drawString("Tap a theme to apply and save",160,230,1);
}

void handleThemeTouch(int x,int y) {
  if(y<32 && x>=250) { state=ST_SETTINGS; needRedraw=true; return; }
  for(int i=0;i<THEME_COUNT;++i) {
    int bx=8+(i%2)*154, by=42+(i/2)*92;
    if(x>=bx && x<bx+150 && y>=by && y<by+84) {
      if(selectedTheme!=i) { selectedTheme=i; prefs.putInt("theme",i); }
      needRedraw=true; return;
    }
  }
}

// =====================================================================
//  КЛАВИАТУРА
// =====================================================================
void pushKey(int x, int y, int w, int h, String label, String value, int special) {
  KeyBox k; k.x = x; k.y = y; k.w = w; k.h = h;
  k.label = label; k.value = value; k.special = special;
  keys.push_back(k);
}

void buildKeyboard() {
  keys.clear(); int h=ROW_H-4;
  const char* ru[3] = {"йцукенгшщзхъ","фывапролджэ","ячсмитьбюё"};
  const char* RU[3] = {"ЙЦУКЕНГШЩЗХЪ","ФЫВАПРОЛДЖЭ","ЯЧСМИТЬБЮЁ"};
  const char* ua[3] = {"йцукенгшщзхї","фівапролджє","ячсмитьбюґ"};
  const char* UA[3] = {"ЙЦУКЕНГШЩЗХЇ","ФІВАПРОЛДЖЄ","ЯЧСМИТЬБЮҐ"};
  const char* sym[3] = {"1234567890","-_./:;,@#?!","()&%+=*'\""};
  const char* sym2[3] = {"<>[]{}|\\~`","$^_#@!?:;",".,-+/*=()"};
  for (int r=0;r<3;r++) {
    String row = kbLayer==L_SYM ? sym[r] : kbLayer==L_SYM2 ? sym2[r] : kbLang==1 ? (kbLayer==L_UPPER ? RU[r]:ru[r]) : kbLang==2 ? (kbLayer==L_UPPER ? UA[r]:ua[r]) : (kbLayer==L_UPPER ? rowsUpper[r]:rowsLower[r]);
    std::vector<String> chars;
    for (int i=0;i<(int)row.length();) { int st=i; nextCode(row,i); chars.push_back(row.substring(st,i)); }
    int n=chars.size(), kw=min(36,320/n), x0=(320-n*kw)/2;
    for (int i=0;i<n;i++) pushKey(x0+i*kw+2,KB_TOP+r*ROW_H,kw-4,h,chars[i],chars[i],0);
  }
  int y=KB_TOP+3*ROW_H;
  pushKey(2,y,42,h,kbLayer==L_SYM || kbLayer==L_SYM2 ? "MORE" : "SHIFT","",1);
  pushKey(47,y,38,h,kbLang==0?"EN":kbLang==1?"RU":"UA","",6);
  pushKey(88,y,38,h,kbLayer==L_SYM || kbLayer==L_SYM2 ? "ABC":"123","",5);
  pushKey(129,y,82,h,"SPACE"," ",3);
  pushKey(214,y,42,h,"DEL","",2);
  pushKey(259,y,59,h,kbTarget==KT_CHAT?"SEND":"SAVE","",4);
}

void drawInputField() {
  tft.fillRect(0,0,320,KB_TOP-2,C_HEADER);
  drawButton(3,4,32,39,"X",C_KEY_SP,C_TEXT,2);
  bool secret = kbTarget!=KT_CHAT;
  int fx=40, fw=secret?232:276;
  tft.fillRoundRect(fx,4,fw,39,7,C_FIELD);
  tft.drawRoundRect(fx,4,fw,39,7,C_LINE);
  tft.setTextDatum(TL_DATUM); tft.setTextColor(C_DIM,C_FIELD);
  tft.drawString(kbTarget==KT_WIFI_PASS ? "WI-FI PASSWORD" : "MESSAGE",fx+6,8,1);
  String shown=inputText;
  if (secret && !revealSecret) { shown=""; for(int i=0;i<(int)inputText.length();) { nextCode(inputText,i); shown+="*"; } }
  shown=fitTail(shown,fw-14);
  uiText(shown,fx+6,20,C_TEXT,C_FIELD);
  int cx=fx+6+uiWidth(shown); if(cx<fx+fw-3) tft.drawFastVLine(cx+1,20,15,C_ACCENT2);
  if(secret) drawButton(276,4,40,39,revealSecret?"Hide":"Show",C_KEY_SP,C_TEXT,1);
}

void drawKeyboard() {
  tft.fillScreen(C_BG); drawInputField(); buildKeyboard();
  for (auto& k:keys) {
    uint16_t bg=k.special==4?C_ACCENT:k.special?C_KEY_SP:C_KEY;
    tft.fillRoundRect(k.x,k.y,k.w,k.h,6,bg); tft.drawRoundRect(k.x,k.y,k.w,k.h,6,k.special==4?C_CORE:C_LINE);
    if (k.special==0) uiText(k.label,k.x+(k.w-uiWidth(k.label))/2,k.y+(k.h-16)/2,C_TEXT,bg);
    else { tft.setTextDatum(MC_DATUM); tft.setTextColor(k.special==4?C_ON_ACCENT:C_TEXT,bg); tft.drawString(k.label,k.x+k.w/2,k.y+k.h/2,1); }
  }
}

void flashKey(const KeyBox& k) {
  tft.drawRoundRect(k.x,k.y,k.w,k.h,6,C_ACCENT2);
}

void keyboardConfirm() {
  if (kbTarget==KT_WIFI_PASS) { wifiPass=inputText; state=ST_CONNECTING; }
  else {
    String msg=inputText; msg.trim();
    if (msg.length()) { addMessage(R_USER,msg); sendPending=true; chatScroll=1000000; }
    state=ST_CHAT;
  }
  inputText=""; revealSecret=false; needRedraw=true;
}

int findKey(int x, int y) {
  for (int i = 0; i < (int)keys.size(); i++)
    if (x >= keys[i].x && x <= keys[i].x + keys[i].w && y >= keys[i].y && y <= keys[i].y + keys[i].h)
      return i;
  return -1;
}

// =====================================================================
//  GROQ API
// =====================================================================
struct ApiJob { String payload; String key; };
struct ApiAnswer { bool ok=false; String text; };
ApiAnswer performGroq(const ApiJob& job) {
  ApiAnswer result;
  if (WiFi.status()!=WL_CONNECTED) { result.text="No Wi-Fi connection."; return result; }
  for(int i=0;i<30 && time(nullptr)<1700000000;i++) vTaskDelay(pdMS_TO_TICKS(200));
  if(time(nullptr)<1700000000) { result.text="Time not synced. Check internet and retry."; return result; }
  WiFiClientSecure client;
  client.setCACert(NEBULA_CA_CERTS);
  HTTPClient https; https.setTimeout(HTTP_TIMEOUT_MS); https.setConnectTimeout(10000);
  if (!https.begin(client,API_URL)) { result.text="HTTPS connection failed."; return result; }
  https.addHeader("Content-Type","application/json"); https.addHeader("Authorization",String("Bearer ")+job.key);
  int code=https.POST(job.payload);
  if(code<=0) { result.text="HTTPS: "+https.errorToString(code); https.end(); return result; }
  if(code==200) {
    JsonDocument filter; filter["choices"][0]["message"]["content"]=true;
    JsonDocument doc;
    // HTTPClient handles chunked encoding when reading getString().
    String body=https.getString();
    if(deserializeJson(doc,body,DeserializationOption::Filter(filter))) result.text="Invalid API response.";
    else { result.text=doc["choices"][0]["message"]["content"].as<String>(); result.ok=result.text.length()>0; if(!result.ok) result.text="Empty response. Try again."; }
  } else if(code==401) result.text="Invalid API key (401).";
  else if(code==429) result.text="Rate limit (429). Try later.";
  else { result.text="Groq HTTP error "+String(code); }
  https.end(); return result;
}
void groqTask(void* ptr) {
  ApiJob* job=static_cast<ApiJob*>(ptr);
  ApiAnswer* answer=new (std::nothrow) ApiAnswer();
  if(answer) *answer=performGroq(*job);
  delete job;
  if(xQueueSend(answerQueue,&answer,portMAX_DELAY)!=pdTRUE) delete answer;
  vTaskDelete(nullptr);
}
void startGroq() {
  if(WiFi.status()!=WL_CONNECTED || !apiKeyOk() || !answerQueue) {
    addMessage(R_ERR,WiFi.status()!=WL_CONNECTED?"No Wi-Fi connection.":!apiKeyOk()?"Set API_KEY in Nebula.cpp and upload.":"Unable to create worker queue.");
    saveChat(); chatScroll=1000000; needRedraw=true; return;
  }
  ApiJob* job=new (std::nothrow) ApiJob();
  if(!job) { addMessage(R_ERR,"Out of memory."); saveChat(); chatScroll=1000000; needRedraw=true; return; }
  job->key=API_KEY;
  {
    JsonDocument req; req["model"]=MODELS[selModel].slug; req["max_completion_tokens"]=MAX_TOKENS;
    req["reasoning_effort"]="low";
    JsonArray msgs=req["messages"].to<JsonArray>();
    JsonObject sys=msgs.add<JsonObject>(); sys["role"]="system"; sys["content"]=String(PERSONAS[selPersona].prompt)+" "+LANGS[selLang].directive;
    int count=0, start=messages.size();
    while(start>0 && count<API_HISTORY) { --start; if(messages[start].role!=R_ERR) ++count; }
    for(int i=start;i<(int)messages.size();i++) { if(messages[i].role==R_ERR) continue; JsonObject m=msgs.add<JsonObject>(); m["role"]=messages[i].role==R_USER?"user":"assistant"; m["content"]=messages[i].text; }
    serializeJson(req,job->payload);
  }
  coreSprite.setColorDepth(8); coreSpriteReady=coreSprite.createSprite(136,120)!=nullptr;
  if(xTaskCreate(groqTask,"groq",12288,job,1,nullptr)!=pdPASS) {
    delete job; if(coreSpriteReady) coreSprite.deleteSprite(); coreSpriteReady=false;
    addMessage(R_ERR,"Not enough memory to start request."); saveChat(); chatScroll=1000000; needRedraw=true; return;
  }
  thinkingSince=millis(); lastCoreFrame=0; state=ST_THINKING; led(0,0,1); needRedraw=true;
}
void pollGroq() {
  ApiAnswer* answer=nullptr;
  if(xQueueReceive(answerQueue,&answer,0)==pdTRUE) {
    if(coreSpriteReady) coreSprite.deleteSprite(); coreSpriteReady=false;
    if(answer) { addMessage(answer->ok?R_AI:R_ERR,answer->text); if(answer->ok) lastUsed=MODELS[selModel].name; }
    else addMessage(R_ERR,"Out of memory.");
    delete answer; led(0,0,0); saveChat(); chatScroll=1000000; state=ST_CHAT; needRedraw=true;
    return;
  }
  if(millis()-lastCoreFrame>=65) { lastCoreFrame=millis(); drawThinkingFrame(); }
}

// =====================================================================
//  ОБРАБОТКА КАСАНИЙ
// =====================================================================
bool wasDown = false;
int  pressKey = -1;
unsigned long pressTime = 0, lastRepeat = 0, lastScrollDraw = 0;
bool chatDragging = false;
int  dragStartY = 0, dragStartScroll = 0;
bool dragMoved = false;

void handleChatTouch_press(int x, int y) {
  if (y < CHAT_HEADER_H) {
    if (x >= 252 && x < 284) { messages.clear(); lastUsed = ""; chatScroll = 0; prefs.remove("chatlog"); needRedraw = true; return; }
    if (x >= 284) { state = ST_SETTINGS; needRedraw = true; return; }
    if (x < 125)  { modelPage = 0; state = ST_MODEL; needRedraw = true; return; }
    return;
  }
  if (y >= QUICK_Y && y < QUICK_Y + QUICK_H) {
    int gap = 4, bw = (SCR_W - gap * 5) / 4;
    for (int i = 0; i < 4; i++) {
      int bx = gap + i * (bw + gap);
      if (x >= bx && x <= bx + bw) {
        inputText = QUICK_PRE[i];
        kbTarget = KT_CHAT; kbLayer = L_LOWER;
        state = ST_KEYBOARD; needRedraw = true;
        return;
      }
    }
    return;
  }
  if (y >= SCR_H - CHAT_INPUT_H) {
    inputText = ""; kbTarget = KT_CHAT; kbLayer = L_LOWER;
    state = ST_KEYBOARD; needRedraw = true; return;
  }
  chatDragging = true; dragStartY = y; dragStartScroll = chatScroll; dragMoved = false;
}

void handleChatTouch_move(int x, int y) {
  if (!chatDragging) return;
  int dy = dragStartY - y;
  if (abs(dy) > 5) dragMoved = true;
  chatScroll = constrain(dragStartScroll + dy, 0, max(0, chatContentH - CHAT_AREA_H));
  if (millis() - lastScrollDraw > 40) { drawChatArea(); lastScrollDraw = millis(); }
}

void handleKeyboardPress(int tx,int ty) {
  if(ty<KB_TOP-2) {
    if(tx<36) { state=kbTarget==KT_WIFI_PASS?ST_WIFI_LIST:ST_CHAT; inputText=""; revealSecret=false; needRedraw=true; }
    else if(tx>=276 && kbTarget!=KT_CHAT) { revealSecret=!revealSecret; drawInputField(); }
    return;
  }
  int ki=findKey(tx,ty); if(ki<0) return;
  KeyBox k=keys[ki]; pressKey=ki; pressTime=millis(); lastRepeat=millis(); flashKey(k);
  switch(k.special) {
    case 0: case 3:
      if(inputText.length()+k.value.length() <= (kbTarget==KT_CHAT?512:64)) inputText+=k.value;
      drawInputField(); break;
    case 1: kbLayer=kbLayer==L_SYM?L_SYM2:kbLayer==L_SYM2?L_SYM:kbLayer==L_LOWER?L_UPPER:L_LOWER; drawKeyboard(); break;
    case 2: delLastChar(); drawInputField(); break;
    case 4: keyboardConfirm(); break;
    case 5: kbLayer=kbLayer==L_SYM||kbLayer==L_SYM2?L_LOWER:L_SYM; drawKeyboard(); break;
    case 6: if(kbTarget==KT_CHAT) { kbLang=(kbLang+1)%3; kbLayer=L_LOWER; drawKeyboard(); } break;
  }
}

// =====================================================================
//  SETUP
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(LED_R, OUTPUT); pinMode(LED_G, OUTPUT); pinMode(LED_B, OUTPUT);
  led(0, 0, 0);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.invertDisplay(TFT_INVERT_COLORS);

  prefs.begin("cydai", false);
  selectedTheme=validTheme(prefs.getInt("theme",DEFAULT_THEME));
  answerQueue=xQueueCreate(1,sizeof(ApiAnswer*));
  // Remove legacy stored key; only API_KEY is used in this version.
  if (prefs.isKey("groqkey")) prefs.remove("groqkey");
  // Old language index 2 meant Turkish: migrate to English once.
  if(prefs.getInt("schema",0)<3) { if(prefs.getInt("lang",0)==2) prefs.putInt("lang",0); prefs.putInt("schema",3); }
  wifiSSID   = prefs.getString("ssid", "");
  selModel   = prefs.getInt("model", 0);
  selPersona = prefs.getInt("persona", 0);
  selLang    = prefs.getInt("lang", 0);
  brightness = prefs.getInt("bright", 210);
  if (selModel < 0 || selModel >= MODEL_COUNT) selModel = 0;
  if (selPersona < 0 || selPersona >= PERSONA_COUNT) selPersona = 0;
  if (selLang < 0 || selLang >= LANG_COUNT) selLang = 0;
  brightness = constrain(brightness, 25, 255);

  applyBrightness();
  drawSplash("Starting...");
  delay(700);

  touchSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  ts.begin(touchSPI);
  ts.setRotation(SCREEN_ROTATION);

  loadChat();

  if (wifiSSID.length() > 0) {
    String savedPass = prefs.getString("pass", "");
    wifiPass = savedPass;
    led(0, 0, 1);
    drawSplash("Connecting WiFi...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSSID.c_str(), savedPass.c_str());
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) delay(200);
    led(0, 0, 0);
  }

  if (WiFi.status() == WL_CONNECTED) {
    syncTime();
    if (messages.empty()) {
      addMessage(R_AI, greetingMsg());
      if (!apiKeyOk()) addMessage(R_ERR, "Set API_KEY in Nebula.cpp and upload.");
    }
    state = ST_CHAT;
  } else {
    scanWifi();
    state = ST_WIFI_LIST;
  }
  needRedraw = true;
}

// =====================================================================
//  LOOP
// =====================================================================
void loop() {
  if (needRedraw) {
    switch (state) {
      case ST_WIFI_LIST: drawWifiList();  break;
      case ST_KEYBOARD:  drawKeyboard();  break;
      case ST_CHAT:      drawChat();      break;
      case ST_SETTINGS:  drawSettings();  break;
      case ST_MODEL:     drawModelList(); break;
      case ST_THINKING:  drawThinking(); break;
      case ST_THEME:     drawThemePicker(); break;
      default: break;
    }
    needRedraw = false;
  }

  if (state == ST_CONNECTING) {
    if (connectWifi()) {
      syncTime();
      if (messages.empty()) addMessage(R_AI, greetingMsg());
      if (!apiKeyOk()) addMessage(R_ERR, "Set API_KEY in Nebula.cpp and upload.");
      state = ST_CHAT;
    } else {
      led(1, 0, 0);
      drawSplash("Connection failed.");
      delay(1800); led(0, 0, 0);
      scanWifi(); state = ST_WIFI_LIST;
    }
    needRedraw = true;
    return;
  }

  if (state == ST_CHAT && sendPending) {
    sendPending = false;
    startGroq();
    return;
  }

  if(state==ST_THINKING) { pollGroq(); delay(12); return; }

  if (state == ST_CHAT && !sendPending && !wasDown && millis() - lastClock > 15000) {
    lastClock = millis();
    drawChatHeader();
  }

  Touch t = readTouch();
  static unsigned long lastTouchTime = 0;
  
  if (t.down && !wasDown && millis() - lastTouchTime > 70) {
    lastTouchTime = millis();
    wasDown = true;
    switch (state) {
      case ST_WIFI_LIST: handleWifiListTouch(t.x, t.y); break;
      case ST_SETTINGS:  handleSettingsTouch(t.x, t.y); break;
      case ST_THEME:     handleThemeTouch(t.x, t.y); break;
      case ST_MODEL:     handleModelTouch(t.x, t.y);    break;
      case ST_CHAT:      handleChatTouch_press(t.x, t.y); break;
      case ST_KEYBOARD:  handleKeyboardPress(t.x, t.y);   break;
      default: break;
    }
  } else if (t.down && wasDown) {
    if (state == ST_CHAT) handleChatTouch_move(t.x, t.y);
    else if (state == ST_KEYBOARD && pressKey >= 0 && pressKey < (int)keys.size() && keys[pressKey].special == 2) {
      unsigned long now = millis();
      if (now - pressTime > 450 && now - lastRepeat > 120) { delLastChar(); drawInputField(); lastRepeat = now; }
    }
  } else if (!t.down && wasDown) {
    wasDown = false;
    if (state == ST_CHAT) chatDragging = false;
    if(state==ST_KEYBOARD && pressKey>=0 && pressKey<(int)keys.size()) { const KeyBox& k=keys[pressKey]; tft.drawRoundRect(k.x,k.y,k.w,k.h,6,k.special==4?C_CORE:C_LINE); }
    pressKey = -1;
  }
  delay(12);
}