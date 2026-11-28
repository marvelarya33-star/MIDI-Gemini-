#include <Arduino.h>
#include <MIDIUSB.h>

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

void noteOn(byte channel, byte pitch, byte velocity) {
  midiEventPacket_t event = {0x09, (byte)(0x90 | channel), pitch, velocity};
  MidiUSB.sendMIDI(event);
}

void noteOff(byte channel, byte pitch, byte velocity) {
  midiEventPacket_t event = {0x08, (byte)(0x80 | channel), pitch, velocity};
  MidiUSB.sendMIDI(event);
}

void controlChange(byte channel, byte control, byte value) {
  midiEventPacket_t event = {0x0B, (byte)(0xB0 | channel), control, value};
  MidiUSB.sendMIDI(event);
}

void pitchBend(byte channel, int bendValue) {
  // bendValue: -8192 .. 8191 -> ubah ke 0 .. 16383
  uint16_t val = (uint16_t)(bendValue + 8192);
  byte lsb = val & 0x7F;
  byte msb = (val >> 7) & 0x7F;
  midiEventPacket_t event = {0x0E, (byte)(0xE0 | channel), lsb, msb};
  MidiUSB.sendMIDI(event);
}

void setup() {
  // Kedipkan LED hijau (PC13) 3 kali untuk menandakan USB berhasil diinisialisasi
  pinMode(PC13, OUTPUT);
  for (uint8_t i = 0; i < 6; i++) {
    digitalWrite(PC13, (i % 2 == 0) ? LOW : HIGH);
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
}

void loop() {
  bool needFlush = false;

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
            noteOn(0, note, 100);
          } else {
            noteOff(0, note, 0);
          }
          needFlush = true;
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
          controlChange(0, ccNum, pressed ? 127 : 0);
          needFlush = true;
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
    pitchBend(0, pbMapped);
    needFlush = true;
  }

  if (needFlush) {
    MidiUSB.flush();
  }

  // Kosongkan buffer MIDI masuk dari host agar endpoint tidak penuh
  while (MidiUSB.read().header != 0) {}

  delay(2);
}
