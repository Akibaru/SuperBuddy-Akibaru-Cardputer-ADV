#include "adv_keyboard.h"

#include <Arduino.h>
#include <algorithm>

#include <utility/Adafruit_TCA8418/Adafruit_TCA8418_registers.h>

AdvPollingTCA8418KeyboardReader::AdvPollingTCA8418KeyboardReader(int interruptPin)
    : interruptPin_(interruptPin) {
}

void AdvPollingTCA8418KeyboardReader::begin() {
  tca8418_.reset(new Adafruit_TCA8418());
  ready_ = tca8418_->begin();
  if (!ready_) {
    Serial.println("[kbd] Cardputer-ADV TCA8418 init failed");
    return;
  }

  tca8418_->matrix(7, 8);
  tca8418_->flush();
  tca8418_->enableInterrupts();

  if (interruptPin_ >= 0) {
    pinMode(interruptPin_, INPUT_PULLUP);
  }

  Serial.println("[kbd] Cardputer-ADV TCA8418 polling reader ready");
}

void AdvPollingTCA8418KeyboardReader::update() {
  if (!ready_) {
    return;
  }

  bool handledEvent = false;
  for (uint8_t i = 0; i < 10; ++i) {
    if (tca8418_->available() == 0) {
      break;
    }

    uint8_t raw = tca8418_->getEvent();
    if (raw == 0) {
      break;
    }

    KeyEventRaw event = decode(raw);
    remap(event);
    applyEvent(event);
    handledEvent = true;
  }

  if (handledEvent) {
    tca8418_->writeRegister8(TCA8418_REG_INT_STAT, TCA8418_REG_STAT_K_INT);
  }
}

AdvPollingTCA8418KeyboardReader::KeyEventRaw AdvPollingTCA8418KeyboardReader::decode(uint8_t eventRaw) const {
  KeyEventRaw ret;
  // Cardputer-ADV/M5Cardputer maps bit 7 as pressed and clear bit 7 as released.
  ret.pressed = (eventRaw & 0x80) != 0;

  uint8_t key = eventRaw & 0x7F;
  if (key == 0) {
    return ret;
  }

  key--;
  ret.row = key / 10;
  ret.col = key % 10;
  return ret;
}

void AdvPollingTCA8418KeyboardReader::remap(KeyEventRaw& key) const {
  uint8_t col = key.row * 2;
  if (key.col > 3) {
    col++;
  }

  uint8_t row = (key.col + 4) % 4;
  key.row = row;
  key.col = col;
}

void AdvPollingTCA8418KeyboardReader::applyEvent(const KeyEventRaw& event) {
  Point2D_t point;
  point.x = event.col;
  point.y = event.row;

  auto it = std::find(_key_list.begin(), _key_list.end(), point);
  if (event.pressed) {
    if (it == _key_list.end()) {
      _key_list.push_back(point);
    }
  } else if (it != _key_list.end()) {
    _key_list.erase(it);
  }
}
