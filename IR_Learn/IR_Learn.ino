/*
  IR_Learn - step 1: read every button of the original remote and save it in the flash.

  How to use (Serial Monitor, 115200 baud, line ending "Newline"):
    1. Point the remote at the TSOP38238 (10-30 cm) and press one button.
    2. The code appears. Type a name for it (e.g. ON, Red, Bright +) and press Enter.
       Just Enter saves it as "Button N"; "-" throws it away.
    3. Repeat for every button. Then upload IR_Transmit to test them.

  Commands while it waits for a button:  list | del 3 | ren 3 New name | clear | help

  Hardware: only the receiver part of the breadboard is needed (TSOP38238 on GPIO3, see the guide).
  Board: "ESP32C6 Dev Module". Keep "Erase All Flash Before Sketch Upload" disabled, or the
  saved buttons are erased by the next upload.
*/
#include "ir_common.h"

enum class Mode { WaitCode, WaitName, ConfirmClear };
Mode mode = Mode::WaitCode;
ir::Code pending;  // the code that waits for a name
String lineBuf;

void printHelp() {
  Serial.println();
  Serial.println("How to learn: press a button on the remote, type a name, press Enter.");
  Serial.println("  Enter alone  saves it as \"Button N\"      -  (minus)  discards it");
  Serial.println("Commands while waiting for a button:");
  Serial.println("  list           show the saved buttons");
  Serial.println("  del 3          delete button #3");
  Serial.println("  ren 3 Red      rename button #3 to \"Red\"");
  Serial.println("  clear          delete ALL buttons (asks first)");
  Serial.println("  help           this text");
}

void printList() {
  int n = ir::buttonCount();
  Serial.printf("\nSaved buttons: %d of %d\n", n, ir::MAX_BUTTONS);
  if (n == 0) return;
  Serial.println("   #  Name                     Code");
  for (int i = 0; i < ir::MAX_BUTTONS; i++) {
    if (!ir::used[i]) continue;
    Serial.printf("  %2d  %-23s  %s\n", i + 1, ir::buttons[i].name, ir::describe(ir::buttons[i].code).c_str());
  }
}

void promptNext() {
  int slot = ir::firstFreeSlot();
  if (slot < 0) {
    Serial.printf("\nAll %d places are used. Delete buttons with \"del N\" or \"clear\".\n", ir::MAX_BUTTONS);
    return;
  }
  Serial.printf("\n>> Press the next button on the remote (it becomes #%d) ...\n", slot + 1);
}

void onCode(const ir::Code &c) {
  if (mode == Mode::ConfirmClear) return;                             // finish the question first
  if (mode == Mode::WaitName && ir::sameCode(c, pending)) return;    // same button pressed again
  bool replaced = (mode == Mode::WaitName);
  pending = c;
  mode = Mode::WaitName;

  Serial.printf("\n%s %s\n", replaced ? "New code instead:" : "Received:", ir::describe(c).c_str());
  ir::printDetails(Serial, c);
  int dup = ir::findButton(c);
  if (dup >= 0) Serial.printf("    Note: this code is already saved as #%d \"%s\".\n", dup + 1, ir::buttons[dup].name);
  int slot = ir::firstFreeSlot();
  if (slot < 0) {
    Serial.println("    No free place left - delete a button first (del N).");
    mode = Mode::WaitCode;
    return;
  }
  Serial.printf("Name for #%d (Enter = \"Button %d\", - = discard): ", slot + 1, slot + 1);
}

void onName(const String &text) {
  mode = Mode::WaitCode;
  Serial.println(text);  // echo what was typed after the prompt
  if (text == "-") {
    Serial.println("Discarded.");
    promptNext();
    return;
  }
  int slot = ir::addButton(text.c_str(), pending);
  if (slot >= 0) {
    Serial.printf("Saved #%d \"%s\"  (%d buttons saved)\n", slot + 1, ir::buttons[slot].name, ir::buttonCount());
  } else if (slot == -1) {
    Serial.println("Not saved: all places are used.");
  } else {
    Serial.println("Not saved: the flash storage is full. Delete some buttons.");
  }
  promptNext();
}

int slotArg(const String &s) {  // "3" or "3 rest" -> slot 2; -1 if not a saved button
  int n = s.toInt();
  if (n < 1 || n > ir::MAX_BUTTONS || !ir::used[n - 1]) {
    Serial.println("No saved button with that number. Type \"list\" to see them.");
    return -1;
  }
  return n - 1;
}

void onCommand(String text) {
  if (text.isEmpty()) return;
  String cmd = text;
  cmd.toLowerCase();
  if (cmd == "list") {
    printList();
  } else if (cmd == "help" || cmd == "?") {
    printHelp();
  } else if (cmd.startsWith("del ")) {
    int slot = slotArg(text.substring(4));
    if (slot < 0) return;
    Serial.printf("Deleted #%d \"%s\".\n", slot + 1, ir::buttons[slot].name);
    ir::deleteButton(slot);
  } else if (cmd.startsWith("ren ")) {
    String rest = text.substring(4);
    rest.trim();
    int space = rest.indexOf(' ');
    int slot = slotArg(rest);
    if (slot < 0) return;
    if (space < 0) {
      Serial.println("Usage: ren 3 New name");
      return;
    }
    ir::setName(ir::buttons[slot].name, rest.substring(space + 1));
    if (!ir::buttons[slot].name[0]) snprintf(ir::buttons[slot].name, ir::NAME_LEN, "Button %d", slot + 1);
    if (ir::storeButton(slot)) Serial.printf("#%d is now \"%s\".\n", slot + 1, ir::buttons[slot].name);
    else Serial.println("Could not save the new name.");
  } else if (cmd == "clear") {
    Serial.printf("Delete all %d saved buttons? Type YES (capitals) and Enter, anything else cancels: ", ir::buttonCount());
    mode = Mode::ConfirmClear;
    return;
  } else {
    Serial.printf("Unknown command \"%s\". Type help.\n", text.c_str());
    return;
  }
  promptNext();
}

void onLine(String text) {
  text.trim();
  switch (mode) {
    case Mode::WaitName:
      onName(text);
      break;
    case Mode::ConfirmClear:
      mode = Mode::WaitCode;
      Serial.println(text);
      if (text == "YES") {
        ir::deleteAll();
        Serial.println("All buttons deleted.");
      } else {
        Serial.println("Cancelled, nothing deleted.");
      }
      promptNext();
      break;
    case Mode::WaitCode:
      onCommand(text);
      break;
  }
}

void readSerial() {
  static bool prevCR = false;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' && prevCR) {  // second half of a CR+LF line ending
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

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== IR Learn - step 1: save the buttons of the original remote ===");
  Serial.printf("IR receiver (TSOP38238) on GPIO%d\n", IR_RX_PIN);

  if (!ir::storageBegin()) Serial.println("ERROR: could not open the flash storage");
  ir::loadButtons();
  if (!ir::beginReceiver()) {
    Serial.printf("ERROR: could not start the IR receiver on GPIO%d\n", IR_RX_PIN);
    return;
  }
  printList();
  printHelp();
  promptNext();
}

void loop() {
  ir::Code c;
  if (ir::poll(c) == ir::Rx::NewCode) onCode(c);
  readSerial();
  delay(2);
}
