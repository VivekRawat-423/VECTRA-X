#include "OledView.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

namespace {

const char *kTitles[4] = { "FORCE", "INPUTS", "SYSTEM", "SETTINGS" };

// Bar that fills left or right of the centre line, norm = -1..+1
void barCentered(U8G2 &g, int x, int y, int w, int h, float norm) {
  if (norm > 1) norm = 1;
  if (norm < -1) norm = -1;
  g.drawFrame(x, y, w, h);
  int cx = x + w / 2;
  int half = (w - 2) / 2;
  int fill = (int)(fabsf(norm) * half + 0.5f);
  g.drawVLine(cx, y, h);
  if (fill > 0) {
    if (norm >= 0) g.drawBox(cx, y + 1, fill, h - 2);
    else           g.drawBox(cx - fill, y + 1, fill, h - 2);
  }
}

// Bar that fills from the left, frac = 0..1
void barSimple(U8G2 &g, int x, int y, int w, int h, float frac) {
  if (frac < 0) frac = 0;
  if (frac > 1) frac = 1;
  g.drawFrame(x, y, w, h);
  int fill = (int)(frac * (w - 2) + 0.5f);
  if (fill > 0) g.drawBox(x + 1, y + 1, fill, h - 2);
}

void header(U8G2 &g, const OledView &v) {
  char buf[24];
  g.setFont(u8g2_font_5x7_tf);
  snprintf(buf, sizeof(buf), "%s %u/%u", kTitles[v.page % 4], (unsigned)(v.page + 1), (unsigned)v.pageCount);
  g.drawStr(0, 7, buf);
  if (v.setupActive) {
    g.drawBox(92, 0, 36, 9);
    g.setDrawColor(0);
    g.drawStr(97, 7, "SETUP");
    g.setDrawColor(1);
  }
  if (v.potLearning) {                         // pot end-point learning is running
    g.drawBox(62, 0, 28, 9);
    g.setDrawColor(0);
    g.drawStr(66, 7, "CAL");
    g.setDrawColor(1);
  }
  g.drawHLine(0, 9, 128);
}

void pageForce(U8G2 &g, const OledView &v) {
  char buf[32];
  for (uint8_t i = 0; i < v.axisCount && i < 2; i++) {
    const OledAxisView &a = v.axis[i];
    const int y0 = 12 + i * 26;
    const float maxc = (a.maxCounts > 1.0f) ? a.maxCounts : 1.0f;
    const float norm = a.delta / maxc;

    g.setFont(u8g2_font_5x7_tf);
    buf[0] = a.name; buf[1] = 0;
    g.drawStr(0, y0 + 7, buf);
    barCentered(g, 8, y0, 86, 9, norm);
    int p = (int)lroundf(norm * 100.0f);
    if (p > 999) p = 999;
    if (p < -999) p = -999;
    snprintf(buf, sizeof(buf), "%+d%%", p);
    g.drawStr(98, y0 + 7, buf);

    g.setFont(u8g2_font_6x10_tf);
    int pkPct = (int)(a.peak / maxc * 100.0f + 0.5f);
    if (pkPct > 999) pkPct = 999;
    if (v.countsPerKg > 0) {
      int kg10 = (int)(a.peak / v.countsPerKg * 10.0f + 0.5f);
      snprintf(buf, sizeof(buf), "pk %d.%dkg  %d%%", kg10 / 10, kg10 % 10, pkPct);
    } else {
      snprintf(buf, sizeof(buf), "pk %d%%", pkPct);
    }
    g.drawStr(0, y0 + 20, buf);
  }
}

void pageInputs(U8G2 &g, const OledView &v) {
  char buf[32];

  // Button checker: filled box = pressed. Slots 0..buttonsShown-1 are the game buttons,
  // the slot after them is the SETUP button, drawn as "S".
  g.setFont(u8g2_font_5x7_tf);
  for (uint8_t slot = 0; slot <= v.buttonsShown; slot++) {
    const bool isSetup = (slot == v.buttonsShown);
    const uint8_t idx = isSetup ? v.setupIndex : slot;
    const int x = (slot % 7) * 18;
    const int y = 12 + (slot / 7) * 12;
    const bool enabled = v.buttonsEnabled && ((v.buttonEnableMask >> idx) & 1u);
    const bool pressed = enabled && ((v.buttonsRaw >> idx) & 1u);

    if (!enabled) { g.drawPixel(x + 8, y + 5); continue; }       // disabled: just a dot
    if (pressed) g.drawBox(x, y, 17, 11); else g.drawFrame(x, y, 17, 11);
    if (isSetup) snprintf(buf, sizeof(buf), "S"); else snprintf(buf, sizeof(buf), "%u", (unsigned)(idx + 1));
    const int tw = (int)strlen(buf) * 5;
    if (pressed) g.setDrawColor(0);
    g.drawStr(x + (17 - tw) / 2, y + 8, buf);
    g.setDrawColor(1);
  }

  // Encoder checker
  g.setFont(u8g2_font_6x10_tf);
  if (v.encoderEnabled) {
    const char *dir = (v.encDir > 0) ? "CW" : (v.encDir < 0) ? "CCW" : "-";
    snprintf(buf, sizeof(buf), "ENC %-3s %ld", dir, (long)v.encCount);
  } else {
    snprintf(buf, sizeof(buf), "ENC off");
  }
  g.drawStr(0, 46, buf);

  // Pot checker
  g.setFont(u8g2_font_5x7_tf);
  const char *names = "ZRS";
  for (uint8_t i = 0; i < 3; i++) {
    const int x = i * 43;
    if (!v.potEnabled[i])   snprintf(buf, sizeof(buf), "%c off", names[i]);
    else if (v.potLearning) snprintf(buf, sizeof(buf), "%c%d-%d", names[i], v.potRawMin[i], v.potRawMax[i]);
    else                    snprintf(buf, sizeof(buf), "%c %d", names[i], v.pot[i]);
    g.drawStr(x, 56, buf);
    barSimple(g, x, 59, 40, 4, v.potEnabled[i] ? v.pot[i] / 1023.0f : 0.0f);
  }
}

void pageSystem(U8G2 &g, const OledView &v) {
  char buf[32];
  g.setFont(u8g2_font_6x10_tf);
  snprintf(buf, sizeof(buf), "HID %u Hz", (unsigned)v.hidHz);
  g.drawStr(0, 20, buf);
  snprintf(buf, sizeof(buf), "ADC X%u Y%u Hz", (unsigned)v.adcHz[0], (unsigned)v.adcHz[1]);
  g.drawStr(0, 30, buf);
  snprintf(buf, sizeof(buf), "CPU H%u X%u Y%u %%", (unsigned)v.hidLoad, (unsigned)v.cellLoad[0], (unsigned)v.cellLoad[1]);
  g.drawStr(0, 40, buf);
  // Which core each task really runs on: 0, 1 or ? (unknown)
  const char cx = (v.coreAdc[0] <= 1) ? (char)('0' + v.coreAdc[0]) : '?';
  const char cy = (v.coreAdc[1] <= 1) ? (char)('0' + v.coreAdc[1]) : '?';
  const char ch = (v.coreHid <= 1) ? (char)('0' + v.coreHid) : '?';
  const char co = (v.coreOled <= 1) ? (char)('0' + v.coreOled) : '?';
  snprintf(buf, sizeof(buf), "Core X%c Y%c H%c O%c", cx, cy, ch, co);
  g.drawStr(0, 50, buf);
  unsigned total = ((unsigned)v.hidLoad + v.cellLoad[0] + v.cellLoad[1]) / 2;
  snprintf(buf, sizeof(buf), "Load %u%% Up %02lu:%02lu:%02lu", total,
           (unsigned long)(v.uptimeSec / 3600), (unsigned long)((v.uptimeSec / 60) % 60), (unsigned long)(v.uptimeSec % 60));
  g.drawStr(0, 60, buf);
}

void pageSettings(U8G2 &g, const OledView &v) {
  char buf[32];
  for (uint8_t i = 0; i < v.axisCount && i < 2; i++) {
    const OledAxisView &a = v.axis[i];
    const int y = 20 + i * 20;
    g.setFont(u8g2_font_6x10_tf);
    snprintf(buf, sizeof(buf), "%c max %dk %s", a.name, (int)(a.maxCounts / 1000.0f), a.invert ? "INV" : "");
    g.drawStr(0, y, buf);
    snprintf(buf, sizeof(buf), "  dz %d%%  expo %d%%", (int)(a.deadzone * 100.0f + 0.5f), (int)(a.expo * 100.0f + 0.5f));
    g.drawStr(0, y + 10, buf);
  }
  g.setFont(u8g2_font_5x7_tf);
  g.drawStr(0, 62, "SETUP+9 save  +12 page");
}

void messageBar(U8G2 &g, const char *msg) {
  g.setDrawColor(1);
  g.drawBox(0, 52, 128, 12);
  g.setDrawColor(0);
  g.setFont(u8g2_font_6x10_tf);
  g.drawStr(3, 61, msg);
  g.setDrawColor(1);
}

// Text for the persistent warning bar, or nullptr if everything is fine
const char *warningText(const OledView &v, char *buf, size_t n) {
  const char names[2] = { 'X', 'Y' };
  size_t len = 0;
  buf[0] = 0;
  for (uint8_t i = 0; i < 2 && i < v.axisCount; i++) {
    if (!v.cellFault[i]) continue;
    const char *what = (v.cellFault[i] & 1) ? "NOSIG" : (v.cellFault[i] & 2) ? "OVLD" : "STUCK";   // short: 21 chars fit
    int w = snprintf(buf + len, n - len, "%s%c %s", len ? "  " : "", names[i], what);
    if (w < 0 || (size_t)w >= n - len) break;
    len += (size_t)w;
  }
  if (len) return buf;
  for (uint8_t i = 0; i < 2 && i < v.axisCount; i++) {
    if (v.tareWait[i]) return "TARE: keep stick still";
  }
  return nullptr;
}

}  // namespace

void oledRender(U8G2 &g, const OledView &v) {
  g.setFontMode(1);          // transparent text, so text over boxes works
  g.setDrawColor(1);
  header(g, v);
  switch (v.page % 4) {
    case 0: pageForce(g, v);    break;
    case 1: pageInputs(g, v);   break;
    case 2: pageSystem(g, v);   break;
    default: pageSettings(g, v); break;
  }
  char warn[24];
  const char *w = warningText(v, warn, sizeof(warn));
  if (w) {                                   // sensor problems always win over setup messages
    messageBar(g, w);
  } else if (v.message && v.message[0]) {
    messageBar(g, v.message);
  }
}
