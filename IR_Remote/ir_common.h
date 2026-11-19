#pragma once
/*
  ir_common.h - IR receive / transmit (ESP32-C6 RMT peripheral) and button storage (NVS flash).

  Shared by IR_Learn, IR_Transmit and IR_Remote. Every sketch folder holds an IDENTICAL copy of
  this file (the Arduino IDE can't include files from outside the sketch folder). If you change
  it, copy it to the other two folders.

  Storage: NVS namespace "irremote", one key per button ("b0".."b39"). All three sketches use the
  same format, so buttons saved with IR_Learn are there in IR_Transmit and IR_Remote. They survive
  power cycles and new uploads; only "Erase All Flash Before Sketch Upload" or the "clear" command
  removes them.

  Hardware:  GPIO2 -> 1 kOhm -> 2N2222A base (IR333-A + 2 x 100 Ohm side by side from 5V on the collector)
             GPIO3 <- TSOP38238 OUT (TSOP powered from 3V3, NOT 5V)
*/
#include <Arduino.h>
#include <Preferences.h>
#include "driver/gpio.h"

#ifndef IR_TX_PIN
#define IR_TX_PIN 2  // to the 2N2222A base through 1 kOhm
#endif
#ifndef IR_RX_PIN
#define IR_RX_PIN 3  // from TSOP38238 OUT (pin 1)
#endif

namespace ir {

// ------------------------------------------------------------------ settings
constexpr uint32_t TICK_HZ = 1000000;       // 1 RMT tick = 1 us
constexpr uint32_t CARRIER_HZ = 38000;      // TSOP38238 / most remotes
constexpr float CARRIER_DUTY = 0.33f;       // 1/3 duty, standard for IR remotes
constexpr uint16_t RX_IDLE_US = 12000;      // silence that ends a frame (NEC repeat gap is ~40 ms)
constexpr uint8_t RX_FILTER_TICKS = 2;      // ignore glitches shorter than 2 us
constexpr int TSOP_MARK_EXCESS_US = 50;     // TSOP stretches bursts slightly; corrected for raw codes
constexpr size_t MIN_RAW_TIMINGS = 9;       // shorter receptions are noise
constexpr uint32_t ECHO_WINDOW_MS = 200;    // receptions this soon after sending are our own signal

constexpr uint16_t NEC_HDR_MARK = 9000, NEC_HDR_SPACE = 4500, NEC_RPT_SPACE = 2250;
constexpr uint16_t NEC_BIT_MARK = 560, NEC_ONE_SPACE = 1690, NEC_ZERO_SPACE = 560;
constexpr uint16_t TRAILING_SPACE_US = 1000;

constexpr size_t MAX_RX_SYMBOLS = 2 * RMT_SYMBOLS_PER_CHANNEL_BLOCK;  // 96 on the C6
constexpr size_t MAX_RAW = 2 * MAX_RX_SYMBOLS;                        // mark/space durations
constexpr int MAX_BUTTONS = 40;
constexpr size_t NAME_LEN = 24;                                       // incl. the terminating 0
constexpr const char *NVS_NAMESPACE = "irremote";

enum : uint8_t { CODE_NONE = 0, CODE_NEC = 1, CODE_RAW = 2 };

struct Code {
  uint8_t type;           // CODE_NONE / CODE_NEC / CODE_RAW
  uint8_t reserved;
  uint16_t rawLen;        // CODE_RAW: number of durations (mark, space, mark, ... ends with a mark)
  uint32_t nec;           // CODE_NEC: 32 bits as sent, LSB first: addr, ~addr (or addr high), cmd, ~cmd
  uint16_t raw[MAX_RAW];  // CODE_RAW: durations in us
};

struct Button {
  char name[NAME_LEN];
  Code code;
};
constexpr size_t BUTTON_HEADER = offsetof(Button, code) + offsetof(Code, raw);  // raw[] is stored only as far as used

enum class Rx {
  Nothing,    // no new reception (or only noise)
  NewCode,    // a code from a remote; poll() filled `out`
  Repeat,     // NEC repeat frame: a remote button is being held down
  Echo,       // something arrived right after we sent (our own signal, not decoded as sent)
  EchoMatch,  // our own NEC transmission came back through the receiver: TX hardware works
};

// ------------------------------------------------------------------ state
inline Button buttons[MAX_BUTTONS];
inline bool used[MAX_BUTTONS];
inline Preferences prefs;

inline rmt_data_t rxSymbols[MAX_RX_SYMBOLS];
inline size_t rxCapacity = MAX_RX_SYMBOLS;
inline size_t rxCount = 0;
inline rmt_data_t txSymbols[MAX_RAW / 2 + 2];
inline bool rxReady = false, txReady = false;
inline Code lastSent;
inline uint32_t echoUntil = 0;

// ------------------------------------------------------------------ helpers
inline uint32_t reverseBits(uint32_t x) {
  uint32_t r = 0;
  for (int i = 0; i < 32; i++, x >>= 1) r = (r << 1) | (x & 1);
  return r;
}

// NEC code from an address (8-bit 00-FF, or extended 16-bit 0100-FFFF) and an 8-bit command
inline Code makeNEC(uint16_t addr, uint8_t cmd) {
  Code c;
  memset(&c, 0, sizeof c);
  c.type = CODE_NEC;
  c.nec = (addr > 0xFF) ? addr : (addr | ((~addr & 0xFFUL) << 8));
  c.nec |= ((uint32_t)cmd << 16) | ((~(uint32_t)cmd & 0xFFUL) << 24);
  return c;
}

inline String describe(const Code &c) {
  char buf[64];
  if (c.type == CODE_NEC) {
    uint8_t a0 = c.nec, a1 = c.nec >> 8, cmd = c.nec >> 16, cmdInv = c.nec >> 24;
    if ((uint8_t)~cmd != cmdInv)
      snprintf(buf, sizeof buf, "NEC 0x%08lX", (unsigned long)c.nec);
    else if ((uint8_t)~a0 == a1)
      snprintf(buf, sizeof buf, "NEC addr 0x%02X cmd 0x%02X", a0, cmd);
    else
      snprintf(buf, sizeof buf, "NEC addr 0x%04X cmd 0x%02X", (unsigned)(c.nec & 0xFFFF), cmd);
  } else if (c.type == CODE_RAW) {
    snprintf(buf, sizeof buf, "RAW (%u timings)", (unsigned)c.rawLen);
  } else {
    snprintf(buf, sizeof buf, "none");
  }
  return String(buf);
}

// Prints the details below a received code: the 32-bit value for NEC, the timings for RAW
inline void printDetails(Print &out, const Code &c) {
  if (c.type == CODE_NEC) {
    out.printf("    32-bit value 0x%08lX   (MSB-first, as in many code tables: 0x%08lX)\n",
               (unsigned long)c.nec, (unsigned long)reverseBits(c.nec));
  } else if (c.type == CODE_RAW) {
    out.print("    timings in us (IR on, off, on, ...):");
    for (size_t i = 0; i < c.rawLen; i++) out.printf("%s%u", (i % 16) ? ", " : "\n      ", c.raw[i]);
    out.println();
  }
}

inline bool sameCode(const Code &a, const Code &b) {
  if (a.type != b.type) return false;
  if (a.type == CODE_NEC) return a.nec == b.nec;
  if (a.type != CODE_RAW || a.rawLen != b.rawLen) return false;
  for (size_t i = 0; i < a.rawLen; i++) {
    int d = (int)a.raw[i] - (int)b.raw[i];
    if (abs(d) > a.raw[i] / 4 + 100) return false;  // 25 % + 100 us
  }
  return true;
}

// Copies a name, trimmed and cut at a UTF-8 character boundary; control characters become spaces
inline void setName(char *dst, String s) {
  s.trim();
  size_t n = s.length();
  if (n > NAME_LEN - 1) {
    n = NAME_LEN - 1;
    while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--;
  }
  memcpy(dst, s.c_str(), n);
  dst[n] = 0;
  for (size_t i = 0; i < n; i++)
    if ((uint8_t)dst[i] < 0x20) dst[i] = ' ';
}

// ------------------------------------------------------------------ storage (NVS)
inline void slotKey(int i, char *key, size_t cap) { snprintf(key, cap, "b%d", i); }

inline bool storageBegin() { return prefs.begin(NVS_NAMESPACE, false); }

inline int loadButtons() {
  int count = 0;
  for (int i = 0; i < MAX_BUTTONS; i++) {
    used[i] = false;
    char key[8];
    slotKey(i, key, sizeof key);
    if (!prefs.isKey(key)) continue;
    size_t len = prefs.getBytesLength(key);
    if (len < BUTTON_HEADER || len > sizeof(Button)) continue;
    Button &b = buttons[i];
    memset(&b, 0, sizeof b);
    prefs.getBytes(key, &b, len);
    b.name[NAME_LEN - 1] = 0;
    bool ok = (b.code.type == CODE_NEC && b.code.rawLen == 0) ||
              (b.code.type == CODE_RAW && b.code.rawLen > 0 && len == BUTTON_HEADER + b.code.rawLen * sizeof(uint16_t));
    if (ok) {
      used[i] = true;
      count++;
    }
  }
  return count;
}

inline bool storeButton(int i) {
  char key[8];
  slotKey(i, key, sizeof key);
  size_t len = BUTTON_HEADER + buttons[i].code.rawLen * sizeof(uint16_t);
  bool ok = prefs.putBytes(key, &buttons[i], len) == len;
  used[i] = ok;
  return ok;
}

// Saves a code with a name in the first free slot. Returns the slot, -1 if all are used, -2 if the flash is full.
inline int addButton(const char *name, const Code &c) {
  for (int i = 0; i < MAX_BUTTONS; i++) {
    if (used[i]) continue;
    Button &b = buttons[i];
    memset(&b, 0, sizeof b);
    setName(b.name, name);
    if (!b.name[0]) snprintf(b.name, NAME_LEN, "Button %d", i + 1);
    b.code = c;
    return storeButton(i) ? i : -2;
  }
  return -1;
}

inline void deleteButton(int i) {
  char key[8];
  slotKey(i, key, sizeof key);
  prefs.remove(key);
  used[i] = false;
}

inline void deleteAll() {
  prefs.clear();
  for (int i = 0; i < MAX_BUTTONS; i++) used[i] = false;
}

inline int firstFreeSlot() {
  for (int i = 0; i < MAX_BUTTONS; i++)
    if (!used[i]) return i;
  return -1;
}

inline int buttonCount() {
  int n = 0;
  for (int i = 0; i < MAX_BUTTONS; i++) n += used[i];
  return n;
}

inline int findButton(const Code &c) {  // slot of a saved button with the same code, or -1
  for (int i = 0; i < MAX_BUTTONS; i++)
    if (used[i] && sameCode(buttons[i].code, c)) return i;
  return -1;
}

inline int findButtonByName(const String &name) {  // not case-sensitive; -1 if none
  for (int i = 0; i < MAX_BUTTONS; i++)
    if (used[i] && name.equalsIgnoreCase(buttons[i].name)) return i;
  return -1;
}

// ------------------------------------------------------------------ receive
inline void armReceiver() {
  rxCount = rxCapacity;
  rmtReadAsync(IR_RX_PIN, rxSymbols, &rxCount);
}

inline bool beginReceiver() {
  // 2 memory blocks (96 symbols) if available, otherwise 1 (48 symbols - still enough for NEC)
  if (rmtInit(IR_RX_PIN, RMT_RX_MODE, RMT_MEM_NUM_BLOCKS_2, TICK_HZ)) {
    rxCapacity = MAX_RX_SYMBOLS;
  } else if (rmtInit(IR_RX_PIN, RMT_RX_MODE, RMT_MEM_NUM_BLOCKS_1, TICK_HZ)) {
    rxCapacity = RMT_SYMBOLS_PER_CHANNEL_BLOCK;
  } else {
    return false;
  }
  rmtSetRxMinThreshold(IR_RX_PIN, RX_FILTER_TICKS);
  rmtSetRxMaxThreshold(IR_RX_PIN, RX_IDLE_US);
  gpio_pullup_en((gpio_num_t)IR_RX_PIN);  // keeps the input quiet when no TSOP is plugged in
  armReceiver();
  rxReady = true;
  return true;
}

// RMT symbols -> durations starting with a mark. The TSOP output is active LOW: level 0 = IR burst.
inline size_t symbolsToDurations(const rmt_data_t *sym, size_t n, uint16_t *out, size_t maxOut) {
  size_t k = 0;
  bool expectMark = true;
  for (size_t i = 0; i < n; i++) {
    for (int half = 0; half < 2; half++) {
      uint16_t d = half ? sym[i].duration1 : sym[i].duration0;
      bool mark = (half ? sym[i].level1 : sym[i].level0) == 0;
      if (d == 0) goto done;              // end marker
      if (k == 0 && !mark) continue;      // skip leading silence
      if (mark != expectMark) {           // same level twice in a row: merge
        out[k - 1] = min<uint32_t>(32767, (uint32_t)out[k - 1] + d);
        continue;
      }
      if (k >= maxOut) goto done;
      out[k++] = d;
      expectMark = !expectMark;
    }
  }
done:
  if (k && !(k & 1)) k--;  // drop the trailing silence so the list ends with a mark
  return k;
}

inline bool closeTo(uint16_t v, uint16_t target) {
  const uint32_t tol = target * 30u / 100u + 100u;  // 30 % + 100 us
  return (uint32_t)v + tol >= target && v <= target + tol;
}

// 0 = not NEC, 1 = NEC frame (value filled), 2 = NEC repeat frame
inline int decodeNEC(const uint16_t *d, size_t n, uint32_t &value) {
  if (n < 3 || !closeTo(d[0], NEC_HDR_MARK)) return 0;
  if (n < 67) return (closeTo(d[1], NEC_RPT_SPACE) && closeTo(d[2], NEC_BIT_MARK)) ? 2 : 0;
  if (!closeTo(d[1], NEC_HDR_SPACE)) return 0;
  uint32_t v = 0;
  for (int i = 0; i < 32; i++) {
    if (!closeTo(d[2 + 2 * i], NEC_BIT_MARK)) return 0;
    uint16_t space = d[3 + 2 * i];
    if (closeTo(space, NEC_ONE_SPACE)) v |= 1UL << i;
    else if (!closeTo(space, NEC_ZERO_SPACE)) return 0;
  }
  if (!closeTo(d[66], NEC_BIT_MARK)) return 0;
  value = v;
  return 1;
}

// Call often from loop(). Returns what arrived; for Rx::NewCode the code is in `out`.
inline Rx poll(Code &out) {
  if (!rxReady || !rmtReceiveCompleted(IR_RX_PIN)) return Rx::Nothing;
  static uint16_t dur[MAX_RAW];
  size_t n = symbolsToDurations(rxSymbols, rxCount, dur, MAX_RAW);
  armReceiver();  // listen for the next frame while this one is decoded

  uint32_t value = 0;
  int nec = decodeNEC(dur, n, value);
  if ((int32_t)(echoUntil - millis()) > 0) {
    return (nec == 1 && lastSent.type == CODE_NEC && value == lastSent.nec) ? Rx::EchoMatch : Rx::Echo;
  }
  if (nec == 2) return Rx::Repeat;
  if (nec == 0 && n < MIN_RAW_TIMINGS) return Rx::Nothing;

  memset(&out, 0, sizeof out);
  if (nec == 1) {
    out.type = CODE_NEC;
    out.nec = value;
  } else {
    out.type = CODE_RAW;
    out.rawLen = n;
    for (size_t i = 0; i < n; i++) {
      int d = dur[i] + ((i & 1) ? TSOP_MARK_EXCESS_US : -TSOP_MARK_EXCESS_US);
      out.raw[i] = constrain(d, 10, 32767);
    }
  }
  return Rx::NewCode;
}

// ------------------------------------------------------------------ transmit
inline bool beginTransmitter() {
  if (!rmtInit(IR_TX_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, TICK_HZ)) return false;
  // carrier_level must be false: the core maps it to "polarity_active_low", and the 38 kHz
  // carrier belongs on the HIGH (LED on) parts of the signal.
  if (!rmtSetCarrier(IR_TX_PIN, true, false, CARRIER_HZ, CARRIER_DUTY)) return false;
  rmtSetEOT(IR_TX_PIN, LOW);  // LED stays off between transmissions
  txReady = true;
  return true;
}

inline rmt_data_t pulse(uint16_t markUs, uint16_t spaceUs) {
  rmt_data_t s;
  s.level0 = 1;  // transistor on -> LED flashes at 38 kHz
  s.duration0 = min<uint16_t>(markUs, 32767);
  s.level1 = 0;  // LED off
  s.duration1 = min<uint16_t>(spaceUs, 32767);
  return s;
}

// Sends one code (one NEC frame, ~70 ms). Blocks until it is out.
inline bool send(const Code &c) {
  if (!txReady) return false;
  size_t n = 0;
  if (c.type == CODE_NEC) {
    txSymbols[n++] = pulse(NEC_HDR_MARK, NEC_HDR_SPACE);
    for (int i = 0; i < 32; i++) txSymbols[n++] = pulse(NEC_BIT_MARK, ((c.nec >> i) & 1) ? NEC_ONE_SPACE : NEC_ZERO_SPACE);
    txSymbols[n++] = pulse(NEC_BIT_MARK, TRAILING_SPACE_US);  // stop bit
  } else if (c.type == CODE_RAW && c.rawLen > 0 && c.rawLen <= MAX_RAW) {
    for (size_t i = 0; i < c.rawLen; i += 2)
      txSymbols[n++] = pulse(c.raw[i], (i + 1 < c.rawLen) ? c.raw[i + 1] : TRAILING_SPACE_US);
  } else {
    return false;
  }
  lastSent = c;
  bool ok = rmtWrite(IR_TX_PIN, txSymbols, n, 1000);
  echoUntil = millis() + ECHO_WINDOW_MS;
  return ok;
}

}  // namespace ir
