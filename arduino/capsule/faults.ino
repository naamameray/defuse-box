/*
 * faults.ino — התקלות: הגרלה, נזק, ופתרון
 * ------------------------------------------------------------
 * כל תקלה יכולה להיות "אמיתית" (הרכיב מחובר, HAS_... = 1 ב-config.h)
 * או "מדומה" (לוחצים על הספרה שלה בשלט). כך המשחק שלם ועובד
 * כבר עכשיו, ומוסיפים אליו רכיב אחד בכל פעם.
 */

bool          active[NUM_FAULTS];         // איזו תקלה פעילה עכשיו
unsigned long faultStartMs[NUM_FAULTS];   // מתי היא התחילה
bool          latePenaltyDone[NUM_FAULTS];
uint8_t       lastFault     = FAULT_NONE; // כדי שלא תגיע אותה תקלה פעמיים ברצף
unsigned long nextFaultAt   = 0;
unsigned long lastDamageMs  = 0;
unsigned long lastStatusMs  = 0;

// --- משתנים של תקלות מסוימות ---
bool          wantBright    = false;      // אור: פנס (true) או כיסוי (false)
uint8_t       clapsWanted   = 0;          // מחיאות: כמה צריך
uint8_t       clapsHeard    = 0;          //         כמה נשמעו
unsigned long lastClapMs    = 0;
int           dotX = 0, dotY = 0;         // נקודה: מיקום ב-1/100 משבצת (0..700)
int           driftX = 0, driftY = 0;     //         לאן היא בורחת
unsigned long lastDotMs     = 0;
unsigned long nextDriftAt   = 0;
char          secretCode[5];              // קוד: מה צריך להקליד
char          typedCode[5];               //      מה הוקלד עד עכשיו
bool          cooling       = false;      // חום: המאוורר הופעל?
unsigned long lastHeatMs    = 0;
uint8_t       voiceWord     = 0;          // תקשורת: איזו מילה

// אור וג'ויסטיק: ממתי מחזיקים נכון (0 = לא מחזיקים).
unsigned long lightHoldMs   = 0;
unsigned long driftHoldMs   = 0;

const uint8_t NUM_WORDS = 4;
const char* const VOICE_WORDS[NUM_WORDS] = { "ROCKET", "ENGINE", "LANDING", "HOUSTON" };

// ============================================================
//  הגרלה
// ============================================================
void faultsReset() {
  for (uint8_t f = 0; f < NUM_FAULTS; f++) active[f] = false;
  cooling      = false;
  lastFault    = FAULT_NONE;
  lastDamageMs = lastStatusMs = lastHeatMs = millis();
  nextFaultAt  = millis() + FIRST_FAULT_MS;
}

bool faultActive(uint8_t f) {
  return active[f];
}

uint8_t activeCount() {
  uint8_t n = 0;
  for (uint8_t f = 0; f < NUM_FAULTS; f++) n += active[f];
  return n;
}

// האם התקלה נפתרת עם הרכיב האמיתי שלה?
bool faultIsReal(uint8_t f) {
  switch (f) {
    case FAULT_LIGHT: return HAS_LIGHT;
    case FAULT_LEAK:  return HAS_MIC;
    case FAULT_DRIFT: return HAS_JOYSTICK;
    case FAULT_COMMS: return HAS_PC;
    default:          return true;        // CODE ו-HEAT משתמשות רק בשלט
  }
}

bool faultUsesRemote(uint8_t f) {
  return f == FAULT_CODE || f == FAULT_HEAT || !faultIsReal(f);
}

// האם שתי תקלות יכולות להיות פעילות ביחד?
bool canCoexist(uint8_t a, uint8_t b) {
  // בזמן הקלדת קוד כל הספרות שייכות לקוד
  if (a == FAULT_CODE && faultUsesRemote(b)) return false;
  if (b == FAULT_CODE && faultUsesRemote(a)) return false;
  // הדיבור והרעש של המאוורר היו נספרים כמחיאות
  if (HAS_MIC) {
    if (a == FAULT_LEAK && (b == FAULT_COMMS || b == FAULT_HEAT)) return false;
    if (b == FAULT_LEAK && (a == FAULT_COMMS || a == FAULT_HEAT)) return false;
  }
  return true;
}

// המרווח מתקצר בהדרגה מתחילת הטיסה ועד הנחיתה
unsigned long nextFaultGap() {
  if (practiceFault != FAULT_NONE) return PRACTICE_GAP_MS;
  bool demo = flightLengthMs == DEMO_TIME_MS;
  unsigned long from = demo ? DEMO_GAP_START_MS : FAULT_GAP_START_MS;
  unsigned long to   = demo ? DEMO_GAP_END_MS   : FAULT_GAP_END_MS;
  unsigned long donePct = (flightLengthMs - remainingMs()) / (flightLengthMs / 100);
  return from - (from - to) * donePct / 100;
}

void spawnFault() {
  if (practiceFault != FAULT_NONE) {
    if (activeCount() == 0) startFault(practiceFault);
    return;
  }
  if (activeCount() >= MAX_ACTIVE_FAULTS) return;

  // אוספים את כל התקלות שמותר להגריל עכשיו, ובוחרים אחת
  uint8_t options[NUM_FAULTS];
  uint8_t count = 0;
  for (uint8_t f = 0; f < NUM_FAULTS; f++) {
    bool ok = !active[f] && f != lastFault;
    for (uint8_t other = 0; other < NUM_FAULTS; other++) {
      if (active[other] && !canCoexist(f, other)) ok = false;
    }
    if (ok) options[count++] = f;
  }
  if (count > 0) startFault(options[random(count)]);
}

void startFault(uint8_t f) {
  active[f]          = true;
  faultStartMs[f]    = millis();
  latePenaltyDone[f] = false;
  lastFault          = f;
  nextFaultAt        = millis() + nextFaultGap();

  switch (f) {
    case FAULT_LIGHT:
      wantBright  = random(2);
      lightHoldMs = 0;
      break;
    case FAULT_LEAK:
      clapsWanted = random(2, 6);          // 2 עד 5
      clapsHeard  = 0;
      micReset();
      break;
    case FAULT_DRIFT:
      dotX = random(2) ? 0 : 700;          // מתחילה באחת הפינות
      dotY = random(2) ? 0 : 700;
      driftX = driftY = 0;
      driftHoldMs = 0;
      lastDotMs = nextDriftAt = millis();
      break;
    case FAULT_CODE:
      for (uint8_t i = 0; i < 4; i++) secretCode[i] = '0' + random(10);
      secretCode[4] = '\0';
      typedCode[0]  = '\0';
      break;
    case FAULT_HEAT:
      heat    = HEAT_START;
      cooling = false;
      break;
    case FAULT_COMMS:
      voiceWord = random(NUM_WORDS);
      break;
  }

  // אם מקלידים עכשיו קוד, האזעקה הייתה עוצרת את קליטת השלט
  if (f == FAULT_CODE || !active[FAULT_CODE]) soundAlarm();
  lcdFocus(f);
  sendFault(F("FAULT:"), f);
  if (f == FAULT_COMMS && HAS_PC) {
    Serial.print(F("VOICE?:"));
    Serial.println(VOICE_WORDS[voiceWord]);
  }
}

void fixFault(uint8_t f) {
  if (!active[f]) return;
  active[f] = false;
  if (f == FAULT_HEAT) {
    heat    = HEAT_NORMAL;
    cooling = false;
    analogWrite(PIN_FAN, 0);
  }
  if (f == FAULT_DRIFT) matrixShowHp();
  soundFixed();
  sendFault(F("FIXED:"), f);
  if (practiceFault != FAULT_NONE) nextFaultAt = millis() + PRACTICE_GAP_MS;
}

// ============================================================
//  בכל סיבוב של loop בזמן טיסה
// ============================================================
void updateFaults() {
  unsigned long now = millis();
  if ((long)(now - nextFaultAt) >= 0 && remainingMs() > NO_FAULTS_LAST_MS) spawnFault();

  if (HAS_LIGHT    && active[FAULT_LIGHT]) updateLightFault();
  if (HAS_MIC      && active[FAULT_LEAK])  updateLeakFault();
  if (HAS_JOYSTICK && active[FAULT_DRIFT]) updateDriftFault();
  if (active[FAULT_HEAT])                  updateHeat();

  updateFaultDamage();
  if (state != STATE_FLIGHT) return;       // התרסקנו

  // את החיים מציגים על המטריצה, חוץ מבזמן משחק הג'ויסטיק
  if (!(HAS_JOYSTICK && active[FAULT_DRIFT])) matrixShowHp();

  if (now - lastStatusMs >= 1000) {        // עדכון למחשב פעם בשנייה
    lastStatusMs += 1000;
    sendStatus();
  }
}

// כל תקלה פעילה מורידה חיים, ומי שמאחרת מקבלת קנס
void updateFaultDamage() {
  unsigned long now = millis();
  while (now - lastDamageMs >= 100) {
    lastDamageMs += 100;
    for (uint8_t f = 0; f < NUM_FAULTS; f++) {
      if (!active[f]) continue;
      if (f == FAULT_HEAT && cooling) continue;   // כבר טיפלתן, רק מחכים שיתקרר
      changeHp(flightLengthMs == DEMO_TIME_MS ? -DEMO_DRAIN : -DRAIN_PER_100MS);
      if (!latePenaltyDone[f] && state == STATE_FLIGHT && now - faultStartMs[f] >= FAULT_LIMIT_MS) {
        latePenaltyDone[f] = true;
        changeHp(-LATE_PENALTY);
      }
      if (state != STATE_FLIGHT) return;
    }
  }
}

// ============================================================
//  הטיפול בכל תקלה
// ============================================================

// ☀️ סופת שמש: פנס או כיסוי, 3 שניות ברצף
void updateLightFault() {
  if (!lightIsRight(wantBright)) lightHoldMs = 0;
  else if (lightHoldMs == 0)     lightHoldMs = millis();
  else if (millis() - lightHoldMs >= HOLD_MS) fixFault(FAULT_LIGHT);
}

// 💨 דליפת לחץ: מספר מחיאות מדויק, ואז שקט
void updateLeakFault() {
  if (clapHeard()) {
    if (clapsHeard < 9) clapsHeard++;
    lastClapMs = millis();
    lcdFocus(FAULT_LEAK);
  }
  if (clapsHeard > 0 && millis() - lastClapMs >= CLAP_END_MS) {
    if (clapsHeard == clapsWanted) {
      fixFault(FAULT_LEAK);
    } else {                               // מספר לא נכון: מתחילות לספור מחדש
      clapsHeard = 0;
      soundWrong();
      changeHp(-WRONG_PENALTY);
    }
  }
}

// 🧭 סטייה ממסלול: מחזיקים את הנקודה בריבוע האמצעי 3 שניות
void updateDriftFault() {
  unsigned long now = millis();
  if (now - lastDotMs < 50) return;        // 20 עדכונים בשנייה
  lastDotMs = now;

  if ((long)(now - nextDriftAt) >= 0) {    // כל 2 שניות היא בורחת לכיוון אחר
    nextDriftAt = now + 2000;
    driftX = random(-DRIFT_SPEED, DRIFT_SPEED + 1);
    driftY = random(-DRIFT_SPEED, DRIFT_SPEED + 1);
  }
  dotX = constrain(dotX + driftX + joystickAxis(false), 0, 700);
  dotY = constrain(dotY + driftY + joystickAxis(true),  0, 700);

  uint8_t col = (dotX + 50) / 100;
  uint8_t row = (dotY + 50) / 100;
  matrixShowDrift(row, col);

  bool centered = (row == 3 || row == 4) && (col == 3 || col == 4);
  if (!centered)             driftHoldMs = 0;
  else if (driftHoldMs == 0) driftHoldMs = now;
  else if (now - driftHoldMs >= HOLD_MS) fixFault(FAULT_DRIFT);
}

// 🔥 התחממות: החום עולה עד שלוחצים 5, ואז המאוורר מקרר
void updateHeat() {
  if (millis() - lastHeatMs < 250) return;
  lastHeatMs = millis();

  if (!cooling) {
    if (heat < 100) heat++;
    return;
  }
  heat -= 2;
  if (heat < HEAT_SAFE) {
    fixFault(FAULT_HEAT);
    return;
  }
  // ככל שחם יותר, המאוורר מהיר יותר
  analogWrite(PIN_FAN, map(heat, HEAT_SAFE, 100, FAN_PWM_MIN, 255));
}

// ============================================================
//  מה שמגיע מהשלט ומהמחשב
// ============================================================
void onFaultDigit(uint8_t digit) {
  if (active[FAULT_CODE]) {                // 💻 בזמן תקלת קוד, כל ספרה היא חלק מהקוד
    uint8_t len = strlen(typedCode);
    if (len < 4) {
      typedCode[len]     = '0' + digit;
      typedCode[len + 1] = '\0';
    }
    lcdFocus(FAULT_CODE);
    return;
  }
  if (digit == 9 && !HAS_RFID) {           // בלי קורא כרטיסים, 9 = הכרטיס
    useCard();
    return;
  }
  if (digit < 1 || digit > NUM_FAULTS) return;
  uint8_t f = digit - 1;
  if (!active[f]) return;

  if (f == FAULT_HEAT) {
    if (!cooling) {
      cooling = true;
      analogWrite(PIN_FAN, 255);           // דחיפה חזקה כדי שהמאוורר יתחיל להסתובב
    }
  } else if (!faultIsReal(f)) {
    fixFault(f);                           // תקלה מדומה: הספרה פותרת אותה
  }
}

void onCodeConfirm() {
  if (!active[FAULT_CODE]) return;
  if (strcmp(typedCode, secretCode) == 0) {
    fixFault(FAULT_CODE);
  } else {
    typedCode[0] = '\0';
    soundWrong();
    changeHp(-WRONG_PENALTY);
  }
}

void onCodeDelete() {
  uint8_t len = strlen(typedCode);
  if (active[FAULT_CODE] && len > 0) typedCode[len - 1] = '\0';
}

// 📡 המחשב סיים לזהות את הדיבור
void onVoiceResult(bool ok) {
  if (state != STATE_FLIGHT || !active[FAULT_COMMS]) return;
  if (ok) {
    fixFault(FAULT_COMMS);
  } else {
    soundWrong();
    Serial.print(F("VOICE?:"));            // מבקשים מהמחשב להקשיב שוב
    Serial.println(VOICE_WORDS[voiceWord]);
  }
}

// ============================================================
//  מה כתוב על ה-LCD לכל תקלה (עד 16 תווים, אנגלית בלבד)
// ============================================================
void faultText(uint8_t f, char* line) {
  if (!faultIsReal(f)) {
    snprintf_P(line, 17, PSTR("%s: PRESS %u"), FAULT_NAMES[f], (unsigned)(f + 1));
    return;
  }
  switch (f) {
    case FAULT_LIGHT:
      if (lightHoldMs != 0)  strcpy_P(line, PSTR("SUN: HOLD IT..."));
      else if (wantBright)   strcpy_P(line, PSTR("SUN: FLASHLIGHT!"));
      else                   strcpy_P(line, PSTR("SUN: COVER LIGHT"));
      break;
    case FAULT_LEAK:
      snprintf_P(line, 17, PSTR("LEAK: CLAP %u (%u)"), (unsigned)clapsWanted, (unsigned)clapsHeard);
      break;
    case FAULT_DRIFT:
      if (driftHoldMs != 0)  strcpy_P(line, PSTR("DRIFT: HOLD IT.."));
      else                   strcpy_P(line, PSTR("DRIFT: CENTER IT"));
      break;
    case FAULT_CODE:
      snprintf_P(line, 17, PSTR("CODE %s > %s"), secretCode, typedCode);
      break;
    case FAULT_HEAT:
      if (cooling)           strcpy_P(line, PSTR("HEAT: COOLING..."));
      else                   strcpy_P(line, PSTR("HEAT: PRESS 5"));
      break;
    case FAULT_COMMS:
      snprintf_P(line, 17, PSTR("SAY: %s"), VOICE_WORDS[voiceWord]);
      break;
  }
}
