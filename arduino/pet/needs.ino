/*
 * needs.ino — הצרכים של החיה: הגרלה, מצב רוח, וטיפול
 * ------------------------------------------------------------
 * כל צורך יכול להיות "אמיתי" (הרכיב מחובר, HAS_... = 1 ב-config.h)
 * או "מדומה" (לוחצים על הספרה שלו בשלט). כך החיה שלמה ועובדת
 * כבר עכשיו, ומוסיפים אליה רכיב אחד בכל פעם.
 */

bool          active[NUM_NEEDS];          // איזה צורך פעיל עכשיו
bool          alreadyHad[NUM_NEEDS];      // מה כבר היה בסיבוב הזה
bool          latePenaltyDone[NUM_NEEDS];
unsigned long needStartMs[NUM_NEEDS];     // מתי הוא התחיל
unsigned long nextNeedAt    = 0;
// טיפלתן בהכול? הצורך הבא מגיע אחרי הפסקה קצרה, ולא מחכים את כל המרווח
const unsigned long REST_MS      = 5000;
const unsigned long DEMO_REST_MS = 4000;
unsigned long lastDrainMs   = 0;
unsigned long lastStatusMs  = 0;

// --- משתנים של צרכים מסוימים ---
unsigned long darkSinceMs   = 0;          // שינה: ממתי חשוך (0 = יש אור)
uint8_t       clapsWanted   = 0;          // קצב: כמה מחיאות צריך
uint8_t       clapsHeard    = 0;          //      כמה נשמעו
unsigned long lastClapMs    = 0;
int           dotX = 0, dotY = 0;         // משחק: מיקום הנקודה ב-1/100 משבצת (0..700)
uint8_t       treatRow = 0, treatCol = 0; //       איפה החטיף
uint8_t       treatsCaught  = 0;
unsigned long lastDotMs     = 0;
unsigned long treatSinceMs  = 0;          //       ממתי החטיף במקום הזה
const unsigned long TREAT_STAY_MS = 6000; //       לא תפסו אותו? הוא קופץ למקום אחר
char          medicineCode[5];            // תרופה: מה צריך להקליד
char          typedCode[5];               //        מה הוקלד עד עכשיו
bool          cooling       = false;      // חום: המאוורר הופעל?
unsigned long lastHeatMs    = 0;
uint8_t       voiceWord     = 0;          // יחס: איזו פקודה

const uint8_t NUM_WORDS = 4;
const char* const VOICE_WORDS[NUM_WORDS] = { "HELLO", "DANCE", "JUMP", "BEAUTIFUL" };

// ============================================================
//  הגרלה
// ============================================================
void needsReset() {
  for (uint8_t n = 0; n < NUM_NEEDS; n++) active[n] = alreadyHad[n] = false;
  cooling     = false;
  lastDrainMs = lastStatusMs = lastHeatMs = millis();
  nextNeedAt  = millis() + FIRST_NEED_MS;
}

bool needActive(uint8_t n) {
  return active[n];
}

uint8_t activeCount() {
  uint8_t count = 0;
  for (uint8_t n = 0; n < NUM_NEEDS; n++) count += active[n];
  return count;
}

// האם הצורך נפתר עם הרכיב האמיתי שלו?
bool needIsReal(uint8_t n) {
  switch (n) {
    case NEED_FOOD:  return HAS_RFID;
    case NEED_SLEEP: return HAS_LIGHT;
    case NEED_MUSIC: return HAS_MIC;
    case NEED_PLAY:  return HAS_JOYSTICK;
    case NEED_LOVE:  return HAS_PC;
    default:         return true;         // COOL ו-MEDICINE משתמשים רק בשלט
  }
}

bool needUsesRemote(uint8_t n) {
  return n == NEED_FOOD || n == NEED_COOL || n == NEED_MEDICINE || !needIsReal(n);
}

// האם שני צרכים יכולים להיות פעילים ביחד?
bool canCoexist(uint8_t a, uint8_t b) {
  // בזמן הקלדת קוד התרופה כל הספרות שייכות לקוד
  if (a == NEED_MEDICINE && needUsesRemote(b)) return false;
  if (b == NEED_MEDICINE && needUsesRemote(a)) return false;
  // משחק החטיפים צריך את הג'ויסטיק ואת כל המטריצה, ואז אי אפשר גם להרדים אותה
  if (a == NEED_PLAY && b == NEED_SLEEP) return false;
  if (b == NEED_PLAY && a == NEED_SLEEP) return false;
  // הדיבור והרעש של המאוורר היו נספרים כמחיאות
  if (HAS_MIC) {
    if (a == NEED_MUSIC && (b == NEED_LOVE || b == NEED_COOL)) return false;
    if (b == NEED_MUSIC && (a == NEED_LOVE || a == NEED_COOL)) return false;
  }
  return true;
}

unsigned long needGap() {
  if (practiceNeed != NEED_NONE) return PRACTICE_GAP_MS;
  if (demoMode)                  return DEMO_GAP_MS;
  return isKid() ? KID_GAP_MS : BABY_GAP_MS;
}

void pickNeed() {
  if (practiceNeed != NEED_NONE) {
    if (activeCount() == 0) startNeed(practiceNeed);
    return;
  }
  if (activeCount() >= MAX_ACTIVE_NEEDS) return;

  // כל הצרכים כבר היו? מתחילים סיבוב חדש
  bool allDone = true;
  for (uint8_t n = 0; n < NUM_NEEDS; n++) if (!alreadyHad[n]) allDone = false;
  if (allDone) {
    if (demoMode) return;                  // במשחק הקצר כל צורך מופיע פעם אחת
    for (uint8_t n = 0; n < NUM_NEEDS; n++) alreadyHad[n] = false;
  }

  // אוספים את כל מה שמותר להגריל עכשיו, ובוחרים אחד
  uint8_t options[NUM_NEEDS];
  uint8_t count = 0;
  for (uint8_t n = 0; n < NUM_NEEDS; n++) {
    bool ok = !active[n] && !alreadyHad[n];
    for (uint8_t other = 0; other < NUM_NEEDS; other++) {
      if (active[other] && !canCoexist(n, other)) ok = false;
    }
    if (ok) options[count++] = n;
  }
  if (count > 0) startNeed(options[random(count)]);
}

void startNeed(uint8_t n) {
  active[n]          = true;
  alreadyHad[n]      = true;
  needStartMs[n]     = millis();
  latePenaltyDone[n] = false;
  nextNeedAt         = millis() + needGap();

  switch (n) {
    case NEED_SLEEP:
      darkSinceMs = 0;
      break;
    case NEED_MUSIC:
      clapsWanted = random(2, 6);          // 2 עד 5
      clapsHeard  = 0;
      micReset();
      break;
    case NEED_PLAY:
      dotX = dotY = 350;                   // מתחילות באמצע
      treatsCaught = 0;
      lastDotMs = millis();
      newTreat();
      break;
    case NEED_MEDICINE:
      for (uint8_t i = 0; i < 4; i++) medicineCode[i] = '0' + random(10);
      medicineCode[4] = '\0';
      typedCode[0]    = '\0';
      break;
    case NEED_COOL:
      heat    = HEAT_START;
      cooling = false;
      break;
    case NEED_LOVE:
      voiceWord = random(NUM_WORDS);
      break;
  }

  // אם מקלידים עכשיו קוד, הצליל היה עוצר את קליטת השלט
  if (n == NEED_MEDICINE || !active[NEED_MEDICINE]) soundNeed();
  lcdFocus(n);
  sendNeed(F("NEED:"), n);
  if (n == NEED_LOVE && HAS_PC) askForVoice();
}

// טיפלנו בצורך: היא שמחה, וגדלה קצת
void careFor(uint8_t n) {
  if (!active[n]) return;
  active[n] = false;
  if (n == NEED_COOL) {
    heat    = HEAT_NORMAL;
    cooling = false;
    analogWrite(PIN_FAN, 0);
  }
  if (n == NEED_FOOD) openDoorForFood();

  changeMood(CARE_BONUS);
  sendNeed(F("CARED:"), n);
  showReaction(n == NEED_LOVE || n == NEED_MUSIC);   // על יחס ומוזיקה היא רוקדת

  if (practiceNeed != NEED_NONE) {
    nextNeedAt = millis() + PRACTICE_GAP_MS;
    if (n == NEED_MUSIC) soundDance(); else soundCared();
    return;
  }

  if (activeCount() == 0) {
    unsigned long rest = millis() + (demoMode ? DEMO_REST_MS : REST_MS);
    if ((long)(nextNeedAt - rest) > 0) nextNeedAt = rest;
  }

  bool wasKid = isKid();
  cares++;
  if (cares >= (demoMode ? DEMO_ADULT_AT : ADULT_AT)) {
    growUp();
  } else if (isKid() && !wasKid) {
    soundGrow();
    Serial.println(F("STAGE:KID"));
  } else {
    if (n == NEED_MUSIC) soundDance(); else soundCared();
  }
}

// ============================================================
//  בכל סיבוב של loop כשהחיה חיה
// ============================================================
void updateNeeds() {
  if ((long)(millis() - nextNeedAt) >= 0) pickNeed();

  if (HAS_LIGHT    && active[NEED_SLEEP]) updateSleep();
  if (HAS_MIC      && active[NEED_MUSIC]) updateMusic();
  if (HAS_JOYSTICK && active[NEED_PLAY])  updatePlay();
  if (active[NEED_COOL])                  updateHeat();
  if (state != STATE_ALIVE) return;

  updateMoodDrain();
  if (state != STATE_ALIVE) return;

  if (millis() - lastStatusMs >= 1000) {   // עדכון למחשב פעם בשנייה
    lastStatusMs += 1000;
    sendStatus();
  }
}

// כל צורך פעיל מוריד את מצב הרוח, ואיחור מוריד עוד
void updateMoodDrain() {
  unsigned long now = millis();
  while (now - lastDrainMs >= 100) {
    lastDrainMs += 100;
    for (uint8_t n = 0; n < NUM_NEEDS; n++) {
      if (!active[n]) continue;
      if (n == NEED_COOL && cooling) continue;    // כבר טיפלתן, רק מחכים שיתקרר
      changeMood(demoMode ? -DEMO_DRAIN : -DRAIN_PER_100MS);
      if (!latePenaltyDone[n] && state == STATE_ALIVE && now - needStartMs[n] >= NEED_LIMIT_MS) {
        latePenaltyDone[n] = true;
        changeMood(-LATE_PENALTY);
      }
      if (state != STATE_ALIVE) return;
    }
  }
}

// ============================================================
//  הטיפול בכל צורך
// ============================================================

// 😴 עייפה: מכסים את חיישן האור 3 שניות ברצף
void updateSleep() {
  if (!isDark())             darkSinceMs = 0;
  else if (darkSinceMs == 0) darkSinceMs = millis();
  else if (millis() - darkSinceMs >= SLEEP_HOLD_MS) careFor(NEED_SLEEP);
}

// 👏 רוצה קצב: מספר מחיאות מדויק, ואז שקט
void updateMusic() {
  if (clapHeard()) {
    if (clapsHeard < 9) clapsHeard++;
    lastClapMs = millis();
    lcdFocus(NEED_MUSIC);
  }
  if (clapsHeard > 0 && millis() - lastClapMs >= CLAP_END_MS) {
    if (clapsHeard == clapsWanted) {
      careFor(NEED_MUSIC);
    } else {                               // מספר לא נכון: מתחילות לספור מחדש
      clapsHeard = 0;
      soundWrong();
      changeMood(-WRONG_PENALTY);
    }
  }
}

// 🎾 משועממת: מזיזים את הנקודה אל החטיף המהבהב, 3 פעמים
void updatePlay() {
  if (millis() - lastDotMs < 50) return;   // 20 עדכונים בשנייה
  lastDotMs = millis();

  dotX = constrain(dotX + joystickAxis(false), 0, 700);
  dotY = constrain(dotY + joystickAxis(true),  0, 700);
  uint8_t col = (dotX + 50) / 100;
  uint8_t row = (dotY + 50) / 100;

  if (row == treatRow && col == treatCol) {
    treatsCaught++;
    if (treatsCaught >= TREATS_TO_CATCH) {
      careFor(NEED_PLAY);
      return;
    }
    if (!active[NEED_MEDICINE]) soundCatch();
    newTreat();
  } else if (millis() - treatSinceMs >= TREAT_STAY_MS) {
    newTreat();
  }
  matrixShowTreat(row, col, treatRow, treatCol);
}

// חטיף חדש, לפחות 3 משבצות מהנקודה כדי שיהיה קצת אתגר.
// תמיד בשורה ובעמודה אחרות, כדי שלא ניתקע אם שורה במטריצה לא נדלקת
void newTreat() {
  int col = (dotX + 50) / 100, row = (dotY + 50) / 100;
  uint8_t oldRow = treatRow, oldCol = treatCol;
  do {
    treatRow = random(8);
    treatCol = random(8);
  } while (treatRow == oldRow || treatCol == oldCol || abs(treatRow - row) + abs(treatCol - col) < 3);
  treatSinceMs = millis();
  Serial.print(F("# caught "));
  Serial.print(treatsCaught);
  Serial.print(F(", dot "));
  Serial.print(row);
  Serial.print(',');
  Serial.print(col);
  Serial.print(F(" treat "));
  Serial.print(treatRow);
  Serial.print(',');
  Serial.println(treatCol);
}

// 🥵 חם לה: החום עולה עד שלוחצים 2, ואז המאוורר מקרר
void updateHeat() {
  if (millis() - lastHeatMs < 250) return;
  lastHeatMs = millis();

  if (!cooling) {
    if (heat < 100) heat++;
    return;
  }
  heat -= 2;
  if (heat < HEAT_SAFE) {
    careFor(NEED_COOL);
    return;
  }
  // ככל שחם יותר, המאוורר מהיר יותר
  analogWrite(PIN_FAN, map(heat, HEAT_SAFE, 100, FAN_PWM_MIN, 255));
}

// ============================================================
//  מה שמגיע מהשלט ומהמחשב
// ============================================================
void onNeedDigit(uint8_t digit) {
  if (active[NEED_MEDICINE]) {             // 💊 כשהיא חולה, כל ספרה היא חלק מהקוד
    uint8_t len = strlen(typedCode);
    if (len < 4) {
      typedCode[len]     = '0' + digit;
      typedCode[len + 1] = '\0';
    }
    lcdFocus(NEED_MEDICINE);
    if (strlen(typedCode) == 4) onCodeConfirm();   // הקוד מלא? בודקים לבד, בלי ⏯
    return;
  }
  if (digit < 1 || digit > NUM_NEEDS) return;
  uint8_t n = digit - 1;
  if (!active[n]) return;

  if (n == NEED_COOL) {
    if (!cooling) {
      cooling = true;
      analogWrite(PIN_FAN, 255);           // דחיפה חזקה כדי שהמאוורר יתחיל להסתובב
    }
  } else if (n == NEED_FOOD || !needIsReal(n)) {
    careFor(n);                            // אוכל עובד תמיד מהשלט, גם אם יש קורא כרטיסים
  }
}

void onCodeConfirm() {
  if (!active[NEED_MEDICINE] || strlen(typedCode) < 4) return;   // ⏯ מיותר לא נחשב לטעות
  if (strcmp(typedCode, medicineCode) == 0) {
    careFor(NEED_MEDICINE);
  } else {
    typedCode[0] = '\0';
    soundWrong();
    changeMood(-WRONG_PENALTY);
  }
}

void onCodeDelete() {
  uint8_t len = strlen(typedCode);
  if (active[NEED_MEDICINE] && len > 0) typedCode[len - 1] = '\0';
}

// 🗣 המחשב סיים לזהות את הדיבור
void onVoiceResult(bool ok) {
  if (state != STATE_ALIVE || !active[NEED_LOVE]) return;
  if (ok) {
    careFor(NEED_LOVE);
  } else {
    if (!active[NEED_MEDICINE]) soundWrong();
    askForVoice();                         // מבקשים מהמחשב להקשיב שוב
  }
}

void askForVoice() {
  Serial.print(F("VOICE?:"));
  Serial.println(VOICE_WORDS[voiceWord]);
}

// ============================================================
//  מה כתוב על ה-LCD לכל צורך (עד 16 תווים, אנגלית בלבד)
// ============================================================
void needText(uint8_t n, char* line) {
  if (!needIsReal(n)) {
    snprintf_P(line, 17, PSTR("%s: PRESS %u"), NEED_NAMES[n], (unsigned)(n + 1));
    return;
  }
  switch (n) {
    case NEED_FOOD:
      strcpy_P(line, PSTR("HUNGRY: CARD / 1"));
      break;
    case NEED_COOL:
      if (cooling) snprintf_P(line, 17, PSTR("AHHH... %u%%"), (unsigned)heat);
      else         snprintf_P(line, 17, PSTR("HOT %u%%: PRESS 2"), (unsigned)heat);
      break;
    case NEED_SLEEP:
      if (darkSinceMs != 0) strcpy_P(line, PSTR("Zzz... KEEP DARK"));
      else                  strcpy_P(line, PSTR("SLEEPY: GO DARK"));
      break;
    case NEED_MUSIC:
      snprintf_P(line, 17, PSTR("CLAP %u TIMES (%u)"), (unsigned)clapsWanted, (unsigned)clapsHeard);
      break;
    case NEED_PLAY:
      snprintf_P(line, 17, PSTR("CATCH TREATS %u/%u"), (unsigned)treatsCaught, (unsigned)TREATS_TO_CATCH);
      break;
    case NEED_MEDICINE:
      snprintf_P(line, 17, PSTR("SICK %s> %s"), medicineCode, typedCode);
      break;
    case NEED_LOVE:
      snprintf_P(line, 17, PSTR("SAY: %s"), VOICE_WORDS[voiceWord]);
      break;
  }
}
