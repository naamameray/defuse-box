/*
 * comms.ino — הודעות בין הארדואינו למחשב, לפי docs/protocol.md
 * ------------------------------------------------------------
 * אותו קוד עובד גם בכבל USB וגם ב-Bluetooth (HC-05 על D0/D1).
 * אפשר גם לכתוב את הפקודות ידנית ב-Serial Monitor (עם Newline).
 */

const uint8_t MAX_LINE = 16;
char    rxLine[MAX_LINE + 1];
uint8_t rxLength = 0;

// אוסף תווים בלי לעצור, ומטפל בהודעה כשהשורה נגמרת
void commsUpdate() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      rxLine[rxLength] = '\0';
      if (rxLength > 0) commsHandleLine(rxLine);
      rxLength = 0;
    } else if (rxLength < MAX_LINE) {
      rxLine[rxLength++] = c;
    }
  }
}

void commsHandleLine(const char* line) {
  if      (strcmp_P(line, PSTR("VOICE_OK"))   == 0) onVoiceResult(true);
  else if (strcmp_P(line, PSTR("VOICE_FAIL")) == 0) onVoiceResult(false);
  else if (strcmp_P(line, PSTR("RESET"))      == 0) goEgg();
  else if (strcmp_P(line, PSTR("START"))      == 0) {
    if (state == STATE_EGG) hatch(false, NEED_NONE);
  } else {
    Serial.print(F("# unknown: "));
    Serial.println(line);
  }
}

// למשל NEED:HOT או CARED:HOT
void sendNeed(const __FlashStringHelper* prefix, uint8_t n) {
  Serial.print(prefix);
  Serial.println(NEED_NAMES[n]);
}

void sendStatus() {
  Serial.print(F("MOOD:"));
  Serial.println(moodPercent());
  Serial.print(F("HEAT:"));
  Serial.println(heat);
}
