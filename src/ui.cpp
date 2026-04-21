#include "ui.h"

#include <Arduino.h>
#include <M5Cardputer.h>
#include <string.h>

#include "app_config.h"
#include "pet.h"
#include "render.h"
#include "settings.h"
#include "state.h"

// Color palette (RGB565)
static constexpr uint16_t COL_BG      = 0x0000;
static constexpr uint16_t COL_FG      = 0xFFFF;
static constexpr uint16_t COL_DIM     = 0x8410;
static constexpr uint16_t COL_ACCENT  = 0x07FF;
static constexpr uint16_t COL_ATTN    = 0xFA20;
static constexpr uint16_t COL_OK      = 0x07E0;
static constexpr uint16_t COL_BATLOW  = 0xF800;

static const char* text(const char* en, const char* zh) {
  return gSettings.language == LANG_ZH ? zh : en;
}

static void setAsciiFont(uint8_t scale = 1) {
  gCanvas.setFont(&fonts::Font0);
  gCanvas.setTextSize(scale);
}

static void setUiFont(uint8_t scale = 1) {
  gCanvas.setFont(&fonts::efontCN_10);
  gCanvas.setTextSize(scale);
}

static uint8_t uiScale() {
  if (gSettings.textScale < 1) return 1;
  if (gSettings.textScale > 3) return 3;
  return gSettings.textScale;
}

void uiInit() {
  renderInit();
}

// Marquee state for gState.msg
static char     _marqMsg[sizeof(gState.msg)] = "";
static int32_t  _marqPx  = 0;
static uint32_t _marqMs  = 0;

void uiInvalidate() {
  // Reset marquee so new content starts from the beginning.
  _marqMsg[0] = '\0';
}

static void drawBatteryIcon(int x, int y, int pct) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  uint16_t c = (pct < 20) ? COL_BATLOW : COL_DIM;
  gCanvas.drawRect(x, y, 18, 8, c);
  gCanvas.fillRect(x + 18, y + 2, 2, 4, c);
  gCanvas.fillRect(x + 2, y + 2, 14 * pct / 100, 4, c);
}

static void printTruncated(const char* s, size_t maxBytes) {
  char buf[96];
  if (maxBytes >= sizeof(buf)) maxBytes = sizeof(buf) - 1;
  strncpy(buf, s ? s : "", maxBytes);
  buf[maxBytes] = '\0';
  gCanvas.print(buf);
}

static void drawHeader() {
  int W = gCanvas.width();

  setAsciiFont(1);
  gCanvas.setTextColor(COL_FG, COL_BG);
  gCanvas.setCursor(4, 4);
  gCanvas.print(SUPERBUDDY_APP_NAME);

  gCanvas.fillCircle(70, 8, 3, gState.connected ? COL_OK : COL_ATTN);

  gCanvas.setTextColor(COL_DIM, COL_BG);
  gCanvas.setCursor(78, 4);
  gCanvas.print("Akibaru");

  char buf[24];
  uint32_t kTokens = gState.tokens / 1000;
  snprintf(buf, sizeof(buf), "%luK", (unsigned long)kTokens);
  gCanvas.setCursor(W - 60, 4);
  gCanvas.print(buf);

  int batPct = M5.Power.getBatteryLevel();
  drawBatteryIcon(W - 26, 4, batPct);

  gCanvas.drawFastHLine(0, 14, W, COL_DIM);
}

static void drawToast() {
  if (!gSettings.toast[0] || (int32_t)(millis() - gSettings.toastUntilMs) >= 0) {
    return;
  }

  int W = gCanvas.width();
  int y = 18;
  gCanvas.fillRoundRect(W - 96, y, 92, 18, 4, 0x2104);
  setUiFont(1);
  gCanvas.setTextColor(COL_ACCENT, 0x2104);
  gCanvas.setCursor(W - 91, y + 4);
  printTruncated(gSettings.toast, 42);
}

static const char* compactStatus() {
  if (!gState.connected) {
    return text("Waiting bridge", "等待桥接");
  }
  if (!gState.everSnapshotted) {
    return text("Linked, idle", "已连接");
  }
  return nullptr;
}

static void drawHome() {
  int H = gCanvas.height();

  drawHeader();

  setAsciiFont(1);
  petDraw();

  int infoX = 130;
  uint8_t scale = uiScale();
  setUiFont(scale);

  gCanvas.setTextColor(COL_FG, COL_BG);
  gCanvas.setCursor(infoX, 24);
  const char* status = compactStatus();
  if (status) {
    printTruncated(status, scale >= 3 ? 10 : 28);
  } else {
    char line[40];
    if (gSettings.language == LANG_ZH) {
      snprintf(line, sizeof(line), "运行 %d/%d", gState.running, gState.total);
    } else {
      snprintf(line, sizeof(line), "running %d/%d", gState.running, gState.total);
    }
    printTruncated(line, scale >= 3 ? 10 : 28);
  }

  setUiFont(1);
  gCanvas.setTextColor(COL_DIM, COL_BG);
  int msgY = scale >= 2 ? 50 : 41;
  int availW = gCanvas.width() - infoX;
  if (gState.everSnapshotted && gState.msg[0]) {
    const char* msg = gState.msg;
    if (strcmp(msg, _marqMsg) != 0) {
      strncpy(_marqMsg, msg, sizeof(_marqMsg) - 1);
      _marqMsg[sizeof(_marqMsg) - 1] = '\0';
      _marqPx = 0;
      _marqMs = millis() + 1200;
    }
    int msgW = (int)strlen(msg) * 6;
    if (msgW > availW) {
      uint32_t now = millis();
      if ((int32_t)(now - _marqMs) >= 0) {
        _marqPx += 2;
        if (_marqPx >= msgW + 20) {
          _marqPx = 0;
          _marqMs = now + 1200;
        } else {
          _marqMs = now + 60;
        }
      }
    } else {
      _marqPx = 0;
    }
    gCanvas.setClipRect(infoX, msgY, availW, 12);
    gCanvas.setCursor(infoX - _marqPx, msgY);
    gCanvas.print(msg);
    gCanvas.clearClipRect();
  } else {
    gCanvas.setCursor(infoX, msgY);
    gCanvas.print(text("Fn+L language", "Fn+L 语言"));
  }

  gCanvas.setCursor(infoX, scale >= 2 ? 66 : 56);
  char tune[40];
  if (gSettings.language == LANG_ZH) {
    snprintf(tune, sizeof(tune), "字%u 音%u", gSettings.textScale, gSettings.volume);
  } else {
    snprintf(tune, sizeof(tune), "Txt%u Vol%u", gSettings.textScale, gSettings.volume);
  }
  gCanvas.print(tune);

  setUiFont(1);
  gCanvas.setTextColor(COL_DIM, COL_BG);
  gCanvas.setCursor(4, H - 12);
  gCanvas.print(gState.connected ? text("Claude Code linked", "Claude Code 已连接")
                                  : text("Run Start-SuperBuddy", "运行一键脚本"));
}

static void drawApproval() {
  int W = gCanvas.width();
  int H = gCanvas.height();
  uint8_t scale = uiScale();

  gCanvas.fillRect(0, 0, W, 18, COL_ATTN);
  setUiFont(1);
  gCanvas.setTextColor(COL_FG, COL_ATTN);
  gCanvas.setCursor(4, 4);
  gCanvas.print(text("APPROVAL PENDING", "等待审批"));

  uint32_t elapsed = (millis() - gState.promptArrivedMs) / 1000;
  uint32_t mm = elapsed / 60;
  uint32_t ss = elapsed % 60;
  char tbuf[12];
  snprintf(tbuf, sizeof(tbuf), "%02lu:%02lu", (unsigned long)mm, (unsigned long)ss);
  setAsciiFont(1);
  gCanvas.setTextColor(COL_FG, COL_ATTN);
  gCanvas.setCursor(W - 34, 5);
  gCanvas.print(tbuf);

  setUiFont(scale);
  gCanvas.setTextColor(COL_FG, COL_BG);
  gCanvas.setCursor(4, 25);
  printTruncated(gState.promptTool[0] ? gState.promptTool : "tool", scale >= 3 ? 12 : 24);

  gCanvas.setTextColor(COL_DIM, COL_BG);
  int hintY = 35 + scale * 9;
  size_t hintBytes = scale >= 3 ? 20 : (scale == 2 ? 32 : 56);
  gCanvas.setCursor(4, hintY);
  printTruncated(gState.promptHint, hintBytes);

  int lineGap = 8 + scale * 8;
  int actionY = H - lineGap * 2;
  int minActionY = hintY + 8 + scale * 8;
  if (actionY < minActionY) {
    actionY = minActionY;
  }
  if (actionY + lineGap >= H) {
    actionY = H - lineGap - 8;
  }

  gCanvas.setTextColor(COL_OK, COL_BG);
  gCanvas.setCursor(4, actionY);
  if (scale >= 3) {
    gCanvas.print("Enter OK");
  } else if (scale == 2) {
    gCanvas.print(text("[Enter] allow", "[Enter] 允许"));
  } else {
    gCanvas.print(text("[Enter] allow once", "[Enter] 允许一次"));
  }

  gCanvas.setTextColor(COL_ATTN, COL_BG);
  gCanvas.setCursor(4, actionY + lineGap);
  if (scale >= 3) {
    gCanvas.print("Del No");
  } else {
    gCanvas.print(text("[Del/Esc] deny", "[Del/Esc] 拒绝"));
  }
}

void uiDraw() {
  gCanvas.fillSprite(COL_BG);

  switch (gState.screen) {
    case SCR_HOME:     drawHome();     break;
    case SCR_APPROVAL: drawApproval(); break;
  }

  drawToast();
  renderPush();
}
