/*
  IR_Transmit - step 2: send the buttons saved by IR_Learn and check that the light reacts.

  How to use (Serial Monitor, 115200 baud, line ending "Newline"):
    3          send button #3
    ON         send the button named "ON" (not case-sensitive)
    all        send every saved button, one every 2 s (all 5 = one every 5 s); any input stops it
    next       send the next button (the BOOT button on the board does the same)
    nec 00 45  send NEC address 00, command 45 (hex) - for codes that were never learned
    list       show the saved buttons            help   show this text

  BOOT button: each press sends the next saved button, so you can test at the light with the
  board on a USB power bank.

  Hardware: the transmitter part of the breadboard (IR333-A + 2N2222A on GPIO2, see the guide).
  If the receiver from the learn layout is still plugged in, every send is checked through it
  ("receiver saw it"), and buttons pressed on the original remote are named.
  Board: "ESP32C6 Dev Module". Keep "Erase All Flash Before Sketch Upload" disabled.
*/
#include "ir_common.h"

constexpr int BOOT_BUTTON_PIN = 9;          // the BOOT button on the DevKitC-1 (LOW when pressed)
constexpr uint32_t DEFAULT_ALL_GAP_MS = 2000;

String lineBuf;
int lastSentSlot = -1;          // for "next" and the BOOT button
bool allRunning = false;        // "all" sequence
int allSlot = -1;
uint32_t allGapMs = DEFAULT_ALL_GAP_MS, allNextAt = 0;
bool receiverOk = false;

void printHelp() {
  Serial.println();
  Serial.println("Commands:");
  Serial.println("  3            send button #3");
  Serial.println("  ON           send the button named ON (not case-sensitive)");
  Serial.println("  all          send every button, one every 2 s   (all 5 = every 5 s, any input stops)");
  Serial.println("  next         send the next button   (or press BOOT on the board)");
  Serial.println("  nec 00 45    send NEC address 00, command 45 (hex)");
  Serial.println("  list         show the saved buttons");
  Serial.println("  help         this text");
}

void printList() {
  int n = ir::buttonCount();
  Serial.printf("\nSaved buttons: %d\n", n);
  if (n == 0) {
    Serial.println("  none - upload IR_Learn first and save the buttons of the remote.");
    return;
  }
  Serial.println("   #  Name                     Code");
  for (int i = 0; i < ir::MAX_BUTTONS; i++) {
    if (!ir::used[i]) continue;
    Serial.printf("  %2d  %-23s  %s\n", i + 1, ir::buttons[i].name, ir::describe(ir::buttons[i].code).c_str());
  }
}

void sendSlot(int slot) {
  const ir::Button &b = ir::buttons[slot];
  bool ok = ir::send(b.code);
  lastSentSlot = slot;
  Serial.printf("Sent #%d \"%s\"  (%s)%s\n", slot + 1, b.name, ir::describe(b.code).c_str(), ok ? "" : "  - SEND FAILED");
}

int nextSlot(int from) {  // next saved slot after `from`, wrapping around; -1 if none
  for (int k = 1; k <= ir::MAX_BUTTONS; k++) {
    int i = (from + k + ir::MAX_BUTTONS) % ir::MAX_BUTTONS;
    if (ir::used[i]) return i;
  }
  return -1;
}

void sendNext() {
  int slot = nextSlot(lastSentSlot);
  if (slot < 0) Serial.println("No saved buttons.");
  else sendSlot(slot);
}

void startAll(uint32_t gapMs) {
  if (ir::buttonCount() == 0) {
    Serial.println("No saved buttons.");
    return;
  }
  allGapMs = gapMs;
  allSlot = -1;
  allRunning = true;
  allNextAt = millis();
  Serial.printf("Sending all %d buttons, one every %.1f s. Type anything to stop.\n", ir::buttonCount(), gapMs / 1000.0);
}

void runAll() {
  if (!allRunning || (int32_t)(millis() - allNextAt) < 0) return;
  int slot = -1;
  for (int i = allSlot + 1; i < ir::MAX_BUTTONS; i++)
    if (ir::used[i]) {
      slot = i;
      break;
    }
  if (slot < 0) {
    allRunning = false;
    Serial.println("All buttons sent.");
    return;
  }
  allSlot = slot;
  sendSlot(slot);
  allNextAt = millis() + allGapMs;
}

void onLine(String text) {
  text.trim();
  if (allRunning) {
    allRunning = false;
    Serial.println("Stopped.");
    if (text.isEmpty()) return;
  }
  if (text.isEmpty()) return;
  String cmd = text;
  cmd.toLowerCase();

  if (cmd == "list") {
    printList();
  } else if (cmd == "help" || cmd == "?") {
    printHelp();
  } else if (cmd == "next") {
    sendNext();
  } else if (cmd == "all" || cmd.startsWith("all ")) {
    float seconds = cmd.length() > 4 ? cmd.substring(4).toFloat() : DEFAULT_ALL_GAP_MS / 1000.0;
    startAll(constrain((uint32_t)(seconds * 1000), 300UL, 60000UL));
  } else if (cmd.startsWith("nec ")) {
    String rest = text.substring(4);
    rest.trim();
    int space = rest.indexOf(' ');
    char *end1, *end2;
    String a = space > 0 ? rest.substring(0, space) : "";
    String c = space > 0 ? rest.substring(space + 1) : "";
    c.trim();
    unsigned long addr = strtoul(a.c_str(), &end1, 16), command = strtoul(c.c_str(), &end2, 16);
    if (a.isEmpty() || c.isEmpty() || *end1 || *end2 || addr > 0xFFFF || command > 0xFF) {
      Serial.println("Usage: nec 00 45   (address 00-FF or 0100-FFFF, command 00-FF, both hex)");
      return;
    }
    ir::Code code = ir::makeNEC(addr, command);
    bool ok = ir::send(code);
    Serial.printf("Sent %s%s\n", ir::describe(code).c_str(), ok ? "" : "  - SEND FAILED");
  } else if (isDigit(cmd[0]) && cmd.toInt() >= 1 && String(cmd.toInt()) == cmd) {
    int n = cmd.toInt();
    if (n > ir::MAX_BUTTONS || !ir::used[n - 1]) Serial.printf("No button #%d. Type \"list\".\n", n);
    else sendSlot(n - 1);
  } else {
    int slot = ir::findButtonByName(text);
    if (slot >= 0) sendSlot(slot);
    else Serial.printf("No button named \"%s\". Type \"list\" or \"help\".\n", text.c_str());
  }
}

void readSerial() {
  static bool prevCR = false;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' && prevCR) {
      prevCR = false;
      continue;
    }
    prevCR = (ch == '\r');
    if (ch == '\r' || ch == '\n') {
      onLine(lineBuf);
      lineBuf = "";
    } else if (lineBuf.length() < 80) {
      lineBuf += ch;
    }
  }
}

void checkBootButton() {
  static bool wasDown = false;
  static uint32_t changedAt = 0;
  bool down = digitalRead(BOOT_BUTTON_PIN) == LOW;
  if (down != wasDown && millis() - changedAt > 40) {  // 40 ms debounce
    wasDown = down;
    changedAt = millis();
    if (down) {
      allRunning = false;
      sendNext();
    }
  }
}

void checkReceiver() {
  ir::Code c;
  switch (ir::poll(c)) {
    case ir::Rx::EchoMatch:
      Serial.println("    receiver saw it - LED and transistor work");
      break;
    case ir::Rx::NewCode: {  // someone pressed the original remote
      int slot = ir::findButton(c);
      if (slot >= 0) Serial.printf("Remote: %s = #%d \"%s\"\n", ir::describe(c).c_str(), slot + 1, ir::buttons[slot].name);
      else Serial.printf("Remote: %s (not saved)\n", ir::describe(c).c_str());
      break;
    }
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== IR Transmit - step 2: test the saved buttons ===");
  Serial.printf("IR LED (via 2N2222A) on GPIO%d, BOOT button sends the next button\n", IR_TX_PIN);
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);

  if (!ir::storageBegin()) Serial.println("ERROR: could not open the flash storage");
  ir::loadButtons();
  if (!ir::beginTransmitter()) Serial.printf("ERROR: could not start the IR transmitter on GPIO%d\n", IR_TX_PIN);
  receiverOk = ir::beginReceiver();  // optional: only used to confirm sends if the TSOP is plugged in

  printList();
  printHelp();
  Serial.println("\nType a number or a name and press Enter.");
}

void loop() {
  readSerial();
  checkBootButton();
  runAll();
  if (receiverOk) checkReceiver();
  delay(2);
}
