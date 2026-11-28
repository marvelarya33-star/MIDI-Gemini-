#include <Arduino.h>
#include <USBComposite.h>

USBMIDI midi;

// Pin matriks & kontrol Angelet XTS-690
const uint8_t colPins[] = {PC13, PA7, PB0, PA0, PA1, PA2, PA3, PA4};
const uint8_t keyRowPins[] = {PB12, PB13, PB14, PB15, PA8, PA9, PA10, PB3};
const uint8_t btnRowPins[] = {PB4, PB5, PB6, PB7, PB8, PB9, PA15, PC14, PC15};

const uint8_t NUM_COLS = sizeof(colPins) / sizeof(colPins[0]);
const uint8_t NUM_KEY_ROWS = sizeof(keyRowPins) / sizeof(keyRowPins[0]);
const uint8_t NUM_BTN_ROWS = sizeof(btnRowPins) / sizeof(btnRowPins[0]);

const uint8_t PITCH_BEND_PIN = PB1;
const uint8_t LED_PIN = PB10;

bool keyState[8][8] = {false};
bool btnState[8][9] = {false};
int lastPitchBend = 0;

void forceUsbReenumerate() {
  // Tarik sementara PA12 (USB D+) ke LOW agar Android mendeteksi ulang perangkat USB
  pinMode(PA12, OUTPUT);
  digitalWrite(PA12, LOW);
  delay(80);
  pinMode(PA12, INPUT);
  delay(50);
}

void blinkStatus(uint8_t times, uint16_t ms) {
  for (uint8_t i = 0; i < times; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(ms);
    digitalWrite(LED_PIN, LOW);
    delay(ms);
  }
}

void setup() {
  // Tes hidup: kedipkan LED hijau bawaan papan (PC13) 3 kali saat startup
  pinMode(PC13, OUTPUT);
  for (uint8_t i = 0; i < 6; i++) {
    digitalWrite(PC13, (i % 2 == 0) ? LOW : HIGH); // LOW = menyala di Blue Pill
    delay(120);
  }

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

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

  forceUsbReenumerate();

  USBComposite.setProductString("Angelet XTS-690 MIDI");
  USBComposite.setManufacturerString("Angelet-STM32");
  midi.begin();

  blinkStatus(3, 120);
}

void loop() {
  midi.poll();

  for (uint8_t c = 0; c < NUM_COLS; c++) {
    digitalWrite(colPins[c], LOW);
    delayMicroseconds(15);

    // Scan 61 tuts (8x8)
    for (uint8_t r = 0; r < NUM_KEY_ROWS; r++) {
      uint8_t idx = c * NUM_KEY_ROWS + r;
      if (idx < 61) {
        bool pressed = (digitalRead(keyRowPins[r]) == LOW);
        if (pressed != keyState[c][r]) {
          keyState[c][r] = pressed;
          uint8_t note = 36 + idx; // C2 ke C7
          if (pressed) {
            midi.sendNoteOn(0, note, 100);
          } else {
            midi.sendNoteOff(0, note, 0);
          }
        }
      }
    }

    // Scan tombol kontrol (8x9)
    for (uint8_t br = 0; br < NUM_BTN_ROWS; br++) {
      bool pressed = (digitalRead(btnRowPins[br]) == LOW);
      if (pressed != btnState[c][br]) {
        btnState[c][br] = pressed;
        uint8_t ccNum = 20 + (c * NUM_BTN_ROWS + br);
        if (ccNum <= 119) {
          midi.sendControlChange(0, ccNum, pressed ? 127 : 0);
        }
      }
    }

    digitalWrite(colPins[c], HIGH);
  }

  // Baca Pitch Bend jika terpasang; jika mengambang, jaga tetap di tengah (0)
  int rawPb = analogRead(PITCH_BEND_PIN);
  int pbMapped = map(rawPb, 0, 4095, -8192, 8191);
  if (abs(pbMapped) < 350) {
    pbMapped = 0;
  }
  if (abs(pbMapped - lastPitchBend) > 120) {
    lastPitchBend = pbMapped;
    midi.sendPitchBend(0, pbMapped);
  }

  delay(2);
}
