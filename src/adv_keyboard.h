#pragma once

#include <memory>

#include <utility/Adafruit_TCA8418/Adafruit_TCA8418.h>
#include <utility/Keyboard/KeyboardReader/KeyboardReader.h>

class AdvPollingTCA8418KeyboardReader : public KeyboardReader {
public:
  explicit AdvPollingTCA8418KeyboardReader(int interruptPin = 11);

  void begin() override;
  void update() override;

private:
  struct KeyEventRaw {
    uint8_t row = 0;
    uint8_t col = 0;
    bool pressed = false;
  };

  KeyEventRaw decode(uint8_t eventRaw) const;
  void remap(KeyEventRaw& key) const;
  void applyEvent(const KeyEventRaw& event);

  std::unique_ptr<Adafruit_TCA8418> tca8418_;
  int interruptPin_;
  bool ready_ = false;
};
