/*
 * sound.ino — צלילים שמתנגנים ברקע, בלי delay()
 * ------------------------------------------------------------
 * כל צליל הוא רשימת תווים (Note). soundUpdate() נקראת בכל loop
 * ועוברת לתו הבא כשהגיע הזמן, כך ששאר הקוד ממשיך לעבוד.
 *
 * אתגר טכני (בשביל המצגת!): גם tone() וגם ספריית IRremote משתמשות
 * ב-Timer2 של הארדואינו. בזמן שצליל מתנגן, קליטת ה-IR משתבשת.
 * הפתרון: לפני צליל קוראים ל-IrReceiver.stopTimer(), ובסוף הצליל
 * ל-IrReceiver.restartTimer() שמחזיר את הטיימר להגדרות של ה-IR.
 * (בדיוק כמו בדוגמה ReceiveDemo של הספרייה.)
 * המחיר: לחיצה על השלט בדיוק בזמן צליל עלולה להתפספס.
 * לכן אין צלילים של צרכים אחרים בזמן הקלדת קוד התרופה (ראו needs.ino).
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

// ======================= הקולות של החיה =======================
void soundHatch() {            // ציוצים של בקיעה
  const Note n[] = { {900, 60}, {0, 80}, {1100, 60}, {0, 80}, {1400, 60}, {1800, 160} };
  soundPlay(n, 6);
}

void soundNeed() {             // "אוּ-אִי?" היא צריכה משהו
  const Note n[] = { {1000, 90}, {0, 40}, {1500, 140} };
  soundPlay(n, 3);
}

void soundCared() {            // ציוץ שמח
  const Note n[] = { {1300, 70}, {1600, 70}, {2000, 140} };
  soundPlay(n, 3);
}

void soundCatch() {            // תפסנו חטיף
  const Note n[] = { {1800, 50} };
  soundPlay(n, 1);
}

void soundWrong() {            // "אה-אה"
  const Note n[] = { {300, 100}, {220, 150} };
  soundPlay(n, 2);
}

void soundGrow() {             // עלתה שלב
  const Note n[] = { {784, 100}, {988, 100}, {1175, 100}, {1568, 300} };
  soundPlay(n, 4);
}

void soundWin() {              // חגיגה
  const Note n[] = { {523, 120}, {659, 120}, {784, 120}, {1047, 200}, {0, 60}, {784, 120}, {1047, 400} };
  soundPlay(n, 7);
}

void soundBye() {              // עצוב ויורד
  const Note n[] = { {600, 250}, {500, 250}, {400, 250}, {300, 600} };
  soundPlay(n, 4);
}

void soundDance() {            // מנגינת ריקוד אחרי מחיאות נכונות
  const Note n[] = {
    {784, 120}, {0, 30}, {784, 120}, {0, 30}, {988, 120}, {1175, 200}, {0, 50},
    {988, 120}, {1175, 120}, {1319, 200}, {0, 50},
    {1175, 120}, {988, 120}, {1175, 120}, {1319, 120}, {1568, 350}
  };
  soundPlay(n, 16);
}
