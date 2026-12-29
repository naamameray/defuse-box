/*
 * sound.ino — צלילים שמתנגנים ברקע, בלי delay()
 * ------------------------------------------------------------
 * כל צליל הוא רשימת תווים (Note). soundUpdate() נקראת בכל loop
 * ועוברת לתו הבא כשהגיע הזמן, כך שהטיימר והשלט ממשיכים לעבוד.
 *
 * אתגר טכני (בשביל המצגת!): גם tone() וגם ספריית IRremote משתמשות
 * ב-Timer2 של הארדואינו. בזמן שצליל מתנגן, קליטת ה-IR משתבשת.
 * הפתרון: לפני צליל קוראים ל-IrReceiver.stopTimer(), ובסוף הצליל
 * ל-IrReceiver.restartTimer() שמחזיר את הטיימר להגדרות של ה-IR.
 * (בדיוק כמו בדוגמה ReceiveDemo של הספרייה.)
 * המחיר: לחיצה על השלט בדיוק בזמן צליל עלולה להתפספס.
 * לכן אין תקתוק ואזעקות בזמן הקלדת קוד (ראו capsule.ino ו-faults.ino).
 */

const uint8_t MAX_NOTES = 24;
Note          noteQueue[MAX_NOTES];
uint8_t       queueLength = 0;
uint8_t       queuePos    = 0;
unsigned long noteEndsAt  = 0;
bool          soundBusy   = false;
unsigned long soundEndedAt = 0;      // מתי נגמר הצליל האחרון

// מתחיל לנגן רצף תווים (מחליף את מה שמתנגן עכשיו)
void soundPlay(const Note* notes, uint8_t count) {
  if (count > MAX_NOTES) count = MAX_NOTES;
  if (!soundBusy) IrReceiver.stopTimer();   // משחררים את Timer2 בשביל tone()
  for (uint8_t i = 0; i < count; i++) noteQueue[i] = notes[i];
  queueLength = count;
  queuePos    = 0;
  soundBusy   = true;
  startNextNote();
}

void startNextNote() {
  if (queuePos >= queueLength) {   // נגמר הרצף
    noTone(PIN_SPEAKER);
    soundBusy = false;
    soundEndedAt = millis();
    IrReceiver.restartTimer();     // מחזירים את Timer2 ל-IR
    return;
  }
  Note n = noteQueue[queuePos++];
  if (n.freq > 0) tone(PIN_SPEAKER, n.freq);
  else            noTone(PIN_SPEAKER);
  noteEndsAt = millis() + n.ms;
}

void soundUpdate() {
  if (soundBusy && (long)(millis() - noteEndsAt) >= 0) startNextNote();
}

bool soundIsBusy() {
  return soundBusy;
}

// מנגן עכשיו או סיים ממש עכשיו? (המיקרופון עוד שומע הד)
bool soundJustPlayed() {
  return soundBusy || millis() - soundEndedAt < MIC_DEAF_MS;
}

void soundStop() {
  queueLength = 0;
  queuePos    = 0;
  if (soundBusy) {
    noTone(PIN_SPEAKER);
    soundBusy = false;
    IrReceiver.restartTimer();
  }
}

// ======================= הצלילים של המשחק =======================
void soundTick() {
  const Note n[] = { {2000, 25} };
  soundPlay(n, 1);
}

void soundStart() {
  const Note n[] = { {440, 120}, {0, 40}, {660, 120}, {0, 40}, {880, 220} };
  soundPlay(n, 5);
}

void soundAlarm() {            // תקלה חדשה: שני צפצופים
  const Note n[] = { {1400, 90}, {0, 50}, {1400, 90} };
  soundPlay(n, 3);
}

void soundFixed() {            // "דינג" עולה
  const Note n[] = { {880, 100}, {0, 20}, {1320, 200} };
  soundPlay(n, 3);
}

void soundWrong() {            // "באזז" נמוך וקצר
  const Note n[] = { {150, 200} };
  soundPlay(n, 1);
}

void soundLanded() {           // צליל יורד ורגוע
  const Note n[] = { {784, 150}, {659, 150}, {523, 300} };
  soundPlay(n, 3);
}

void soundWin() {              // דו-מי-סול-דו
  const Note n[] = { {523, 150}, {659, 150}, {784, 150}, {0, 60}, {1047, 450} };
  soundPlay(n, 5);
}

void soundCrash() {             // צליל יורד ואז רעם נמוך
  Note n[MAX_NOTES];
  uint8_t count = 0;
  for (uint16_t f = 1200; f > 150 && count < MAX_NOTES - 1; f -= 55) {
    n[count++] = { f, 30 };
  }
  n[count++] = { 80, 600 };
  soundPlay(n, count);
}
