#include <Arduino.h>
#include <USBComposite.h>

USBMIDI midi;

const uint8_t NUM_COLS = 8;
const uint8_t colPins[NUM_COLS] = {PC13, PA7, PB0, PA0, PA1, PA2, PA3, PA4};

const uint8_t NUM_KEY_ROWS = 8;
const uint8_t keyRowPins[NUM_KEY_ROWS] = {PA15, PB3, PB4, PB5, PB6, PB7, PB8, PB9};

const uint8_t NUM_BTN_ROWS = 9;
const uint8_t btnRowPins[NUM_BTN_ROWS] = {PB12, PB13, PB14, PB15, PA8, PA9, PA10, PA5, PA6};

const uint8_t PITCH_BEND_PIN = PB1;
const uint8_t LED_PIN = PB10;

const uint8_t MIDI_CHANNEL = 0;
const uint8_t BASE_NOTE = 36;
const uint8_t DEFAULT_VELOCITY = 100;
const unsigned long DEBOUNCE_MS = 12;

bool keyState[NUM_COLS][NUM_KEY_ROWS] = {false};
unsigned long keyDebounce[NUM_COLS][NUM_KEY_ROWS] = {0};

bool btnState[NUM_COLS][NUM_BTN_ROWS] = {false};
unsigned long btnDebounce[NUM_COLS][NUM_BTN_ROWS] = {0};

int lastPitchBend = 8192;
int centerAdc = 2048;

void setActivityLed(bool active) {
  digitalWrite(LED_PIN, active ? LOW : HIGH);
}

void setup() {
  disableDebugPorts();

  pinMode(LED_PIN, OUTPUT);
  setActivityLed(false);

  for (uint8_t c = 0; c < NUM_COLS; c++) {
    pinMode(colPins[c], OUTPUT);
    digitalWrite(colPins[c], HIGH);
  }

  for (uint8_t r = 0; r < NUM_KEY_ROWS; r++) {
    pinMode(keyRowPins[r], INPUT_PULLUP);
  }
  for (uint8_t r = 0; r < NUM_BTN_ROWS; r++) {
    pinMode(btnRowPins[r], INPUT_PULLUP);
  }

  delay(50);
  long sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(PITCH_BEND_PIN);
    delay(2);
  }
  centerAdc = constrain(sum / 16, 500, 3595);

  USBComposite.setProductString("Angelet XTS-690 MIDI");
  midi.begin();
  while (!USBComposite);

  for (int i = 0; i < 3; i++) {
    setActivityLed(true);
    delay(80);
    setActivityLed(false);
    delay(80);
  }
}

void scanMatrix() {
  unsigned long now = millis();

  for (uint8_t c = 0; c < NUM_COLS; c++) {
    digitalWrite(colPins[c], LOW);
    delayMicroseconds(15);

    for (uint8_t r = 0; r < NUM_KEY_ROWS; r++) {
      uint8_t keyIndex = (c * NUM_KEY_ROWS) + r;
      if (keyIndex >= 61) continue;

      bool pressed = (digitalRead(keyRowPins[r]) == LOW);
      if (pressed != keyState[c][r] && (now - keyDebounce[c][r]) > DEBOUNCE_MS) {
        keyDebounce[c][r] = now;
        keyState[c][r] = pressed;
        uint8_t note = BASE_NOTE + keyIndex;

        if (pressed) {
          midi.sendNoteOn(MIDI_CHANNEL, note, DEFAULT_VELOCITY);
        } else {
          midi.sendNoteOff(MIDI_CHANNEL, note, 0);
        }
        setActivityLed(pressed);
      }
    }

    for (uint8_t r = 0; r < NUM_BTN_ROWS; r++) {
      bool pressed = (digitalRead(btnRowPins[r]) == LOW);
      if (pressed != btnState[c][r] && (now - btnDebounce[c][r]) > DEBOUNCE_MS) {
        btnDebounce[c][r] = now;
        btnState[c][r] = pressed;
        uint8_t ccNumber = 20 + (c * NUM_BTN_ROWS) + r;

        if (ccNumber <= 127) {
          midi.sendControlChange(MIDI_CHANNEL, ccNumber, pressed ? 127 : 0);
        }
        setActivityLed(pressed);
      }
    }

    digitalWrite(colPins[c], HIGH);
  }
}

void readPitchBend() {
  int raw = analogRead(PITCH_BEND_PIN);
  int diff = raw - centerAdc;

  if (abs(diff) < 120) {
    diff = 0;
  }

  int bendValue = 8192;
  if (diff > 0) {
    bendValue = map(diff, 120, 4095 - centerAdc, 8192, 16383);
  } else if (diff < 0) {
    bendValue = map(diff, -(centerAdc - 120), -120, 0, 8192);
  }
  bendValue = constrain(bendValue, 0, 16383);

  if (abs(bendValue - lastPitchBend) > 64) {
    midi.sendPitchChange(MIDI_CHANNEL, bendValue);
    lastPitchBend = bendValue;
  }
}

void loop() {
  midi.poll();
  scanMatrix();
  readPitchBend();
}
