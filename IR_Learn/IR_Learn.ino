/*
  IR_Learn - step 1: read every button of the original remote and save it in the flash.

  How to use (Serial Monitor, 115200 baud, line ending "Newline"):
    1. Point the remote at the TSOP38238 (10-30 cm) and press one button.
    2. The code appears. Type a name for it (e.g. ON, Red, Bright +) and press Enter.
       Just Enter saves it as "Button N"; "-" throws it away.
    3. Repeat for every button. Then upload IR_Transmit to test them.

  A button that is already saved is not saved again. It says "Key already registered" with its
  number and name; Enter goes on learning, r renames it.

  Commands while it waits for a button:  list | del 3 | ren 3 New name | renumber | clear | help

  Hardware: only the receiver part of the breadboard is needed (TSOP38238 on GPIO3, see the guide).
  Board: "ESP32C6 Dev Module". Keep "Erase All Flash Before Sketch Upload" disabled, or the
  saved buttons are erased by the next upload.
*/
#include "ir_common.h"

enum class Mode {
  WaitCode,      // waiting for a button (or a command)
  WaitName,      // a new code waits for its name
  KnownKey,      // the button is already saved: go on or rename?
  RenameKnown,   // waiting for the new name of that saved button
  ConfirmClear,  // "clear" asks for YES
};
Mode mode = Mode::WaitCode;
ir::Code pending;    // the last received code (WaitName: the one that waits for a name)
int knownSlot = -1;  // KnownKey / RenameKnown: the saved button that was pressed again
String lineBuf;

void printHelp() {
  Serial.println();
  Serial.println("How to learn: press a button on the remote, type a name, press Enter.");
  Serial.println("  Enter alone  saves it as \"Button N\"      -  (minus)  discards it");
  Serial.println("A button that is already saved is not saved again:");
  Serial.println("  Enter alone  goes on learning             r  renames it");
  Serial.println("Commands while waiting for a button:");
  Serial.println("  list           show the saved buttons");
  Serial.println("  del 3          delete button #3");
  Serial.println("  ren 3 Red      rename button #3 to \"Red\"");
  Serial.println("  renumber       close the gaps: number the buttons 1, 2, 3 ... in the same order");
  Serial.println("  clear          delete ALL buttons (asks first)");
  Serial.println("  help           this text");
}

void printList() {
  int n = ir::buttonCount();
  Serial.printf("\nSaved buttons: %d of %d\n", n, ir::MAX_BUTTONS);
  if (n == 0) return;
  Serial.println("   #  Name                     Code");
  int doubles = 0;
  for (int i = 0; i < ir::MAX_BUTTONS; i++) {
    if (!ir::used[i]) continue;
    int first = ir::findButton(ir::buttons[i].code);  // lowest number with the same code
    char note[32] = "";
    if (first >= 0 && first != i) {
      snprintf(note, sizeof note, "   <- same code as #%d", first + 1);
      doubles++;
    }
    Serial.printf("  %2d  %-23s  %s%s\n", i + 1, ir::buttons[i].name, ir::describe(ir::buttons[i].code).c_str(), note);
  }
  if (doubles > 0) {
    Serial.printf("%d button(s) saved twice. Delete the extra ones with \"del N\"; to keep the better name,\n", doubles);
    Serial.println("rename the remaining one first (\"ren N name\").");
  }
  int last = ir::MAX_BUTTONS - 1;
  while (last >= 0 && !ir::used[last]) last--;
  if (last + 1 > n) Serial.println("There are gaps in the numbers. \"renumber\" closes them.");
}

// Moves the saved buttons down so they are numbered 1..N without gaps, in the same order.
// Each button is written to its new place before the old one is removed, so a power cut can
// at worst leave one button saved twice (list shows it), never lose one.
// Returns how many buttons moved, or -1 if writing the flash failed.
int renumberButtons() {
  int moved = 0, to = 0;
  for (int from = 0; from < ir::MAX_BUTTONS; from++) {
    if (!ir::used[from]) continue;
    if (from != to) {
      ir::buttons[to] = ir::buttons[from];
      if (!ir::storeButton(to)) return -1;  // the button is still at its old place
      ir::deleteButton(from);
      moved++;
    }
    to++;
  }
  return moved;
}

void promptNext() {
  int slot = ir::firstFreeSlot();
  if (slot < 0) {
    Serial.printf("\nAll %d places are used. Delete buttons with \"del N\" or \"clear\".\n", ir::MAX_BUTTONS);
    return;
  }
  Serial.printf("\n>> Press the next button on the remote (it becomes #%d) ...\n", slot + 1);
}

void askKnownKey() {
  Serial.print("Enter = go on learning, r = rename it: ");
}

void onCode(const ir::Code &c) {
  if (mode == Mode::ConfirmClear) return;                          // finish the question first
  if (mode != Mode::WaitCode && ir::sameCode(c, pending)) return;  // same button pressed again
  bool replaced = (mode == Mode::WaitName);                       // an unnamed code is dropped
  if (mode == Mode::RenameKnown) Serial.println("\n(rename cancelled)");
  pending = c;

  Serial.printf("\n%s %s\n", replaced ? "New code instead:" : "Received:", ir::describe(c).c_str());

  int known = ir::findButton(c);
  if (known >= 0) {
    knownSlot = known;
    mode = Mode::KnownKey;
    Serial.printf("Key already registered as #%d \"%s\" - not saved again.\n", known + 1, ir::buttons[known].name);
    askKnownKey();
    return;
  }

  ir::printDetails(Serial, c);
  int slot = ir::firstFreeSlot();
  if (slot < 0) {
    Serial.println("    No free place left - delete a button first (del N).");
    mode = Mode::WaitCode;
    return;
  }
  mode = Mode::WaitName;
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

void renameButton(int slot, const String &name) {
  ir::setName(ir::buttons[slot].name, name);
  if (!ir::buttons[slot].name[0]) snprintf(ir::buttons[slot].name, ir::NAME_LEN, "Button %d", slot + 1);
  if (ir::storeButton(slot)) Serial.printf("#%d is now \"%s\".\n", slot + 1, ir::buttons[slot].name);
  else Serial.println("Could not save the new name.");
}

void onKnownKey(const String &text) {  // answer to "Enter = go on learning, r = rename it"
  Serial.println(text);
  String t = text;
  t.toLowerCase();
  if (t.isEmpty()) {
    mode = Mode::WaitCode;
    promptNext();
  } else if (t == "r" || t == "ren" || t == "rename") {
    mode = Mode::RenameKnown;
    Serial.printf("New name for #%d (Enter = keep \"%s\"): ", knownSlot + 1, ir::buttons[knownSlot].name);
  } else {
    askKnownKey();  // anything else: ask again
  }
}

void onRenameKnown(const String &text) {
  mode = Mode::WaitCode;
  Serial.println(text);
  if (text.isEmpty() || text == "-") {
    Serial.printf("Name kept: #%d \"%s\".\n", knownSlot + 1, ir::buttons[knownSlot].name);
  } else {
    renameButton(knownSlot, text);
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
    renameButton(slot, rest.substring(space + 1));
  } else if (cmd == "renumber") {
    int moved = renumberButtons();
    if (moved < 0) {
      Serial.println("Could not write the flash - stopped. Type \"list\" to check.");
    } else if (moved == 0) {
      Serial.println("No gaps - nothing to move.");
    } else {
      Serial.printf("Moved %d button(s). They are now numbered 1-%d:\n", moved, ir::buttonCount());
      printList();
    }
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
    case Mode::KnownKey:
      onKnownKey(text);
      break;
    case Mode::RenameKnown:
      onRenameKnown(text);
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
