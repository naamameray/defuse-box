/*
 * capsule.ino — סימולטור "קפסולת הנחיתה"
 * ============================================================
 * הטיימר סופר לאחור עד הנחיתה. בדרך הארדואינו מגריל תקלות,
 * וכל תקלה שלא טופלה מורידה חיים. מי שמגיעה ל-00:00 בחיים
 * מגישה את כרטיס המפקד, והסרוו פותח את דלת החילוץ.
 *
 * כפתורים כשהקפסולה מחכה להתחלה:
 *   ⏯ PLAY  -> משימה מלאה (5 דקות)
 *   0        -> משימה קצרה להצגה (90 שניות)
 *   1 עד 6   -> אימון על תקלה אחת, בלי ירידת חיים. מצוין לבדיקת רכיב!
 * בכל רגע:
 *   CH       -> איפוס (לסגור את הדלת לפני כן!)
 *
 * מבנה הקוד (כל קובץ הוא לשונית ב-IDE):
 *   capsule.ino  - מכונת המצבים: התחלה, טיסה, נחיתה, ניצחון, התרסקות
 *   config.h     - פינים, מה מחובר, חוקי המשחק וכיול
 *   faults.ino   - הגרלת התקלות והטיפול בכל אחת
 *   sensors.ino  - קריאת החיישנים: אור, מיקרופון, ג'ויסטיק, כרטיס
 *   comms.ino    - הודעות מהמחשב ואליו
 *   display.ino  - LCD, טיימר ומטריצה
 *   sound.ino    - צלילים ברקע (בלי delay)
 *
 * הודעות ל-Serial (9600) לפי docs/protocol_capsule.md.
 * שורות שמתחילות ב-# הן הודעות דיבאג בלבד.
 */
#include <Wire.h>
#include <SPI.h>
#include <LiquidCrystal_I2C.h>
#include <TM1637Display.h>
#include <MD_MAX72xx.h>
#include <Servo.h>
#define DECODE_NEC            // השלט שלנו משתמש בפרוטוקול NEC בלבד -> קוד קטן יותר
#include <IRremote.hpp>       // חייב להופיע רק פעם אחת בכל הפרויקט!
#include "config.h"
#if HAS_RFID
#include <MFRC522.h>
#endif

// ---------- רשימת הפונקציות מכל הלשוניות ----------
void setup();
void loop();
void handleIr();
int8_t irToDigit(uint8_t cmd);
void onKey(uint8_t cmd);
void goIdle();
void startFlight(unsigned long lengthMs, uint8_t practice);
void updateFlight();
void land();
void updateLanded();
void openHatch();
void updateSuccess();
void crash();
void updateCrashed();
void changeHp(int delta);
uint8_t hpPercent();
void useCard();
unsigned long remainingMs();
// faults.ino
void faultsReset();
bool faultActive(uint8_t f);
bool faultIsReal(uint8_t f);
bool faultUsesRemote(uint8_t f);
bool canCoexist(uint8_t a, uint8_t b);
uint8_t activeCount();
unsigned long nextFaultGap();
void spawnFault();
void startFault(uint8_t f);
void fixFault(uint8_t f);
void updateFaults();
void updateFaultDamage();
void updateLightFault();
void updateLeakFault();
void updateDriftFault();
void updateHeat();
void onFaultDigit(uint8_t digit);
void onCodeConfirm();
void onCodeDelete();
void onVoiceResult(bool ok);
void faultText(uint8_t f, char* line);
// sensors.ino
void sensorsBegin();
void calibrateLight();
bool lightIsRight(bool wantBright);
void micReset();
bool clapHeard();
int joystickAxis(bool vertical);
bool cardPresented();
// comms.ino
void commsUpdate();
void commsHandleLine(const char* line);
void sendFault(const __FlashStringHelper* prefix, uint8_t f);
void sendStatus();
// display.ino
void lcdLine(uint8_t row, const char* text);
void lcdLineF(uint8_t row, const __FlashStringHelper* text);
void lcdShowIdle();
void lcdShowFlight();
void lcdFocus(uint8_t f);
void lcdShowLanded();
void lcdShowWin();
void lcdShowCrash();
void timerShowMs(unsigned long ms, bool colonOn);
void matrixDraw(const uint8_t rows[8]);
void matrixClear();
void matrixShowHp();
void matrixShowDrift(uint8_t row, uint8_t col);
void matrixShowCheck();
void matrixShowX(bool on);
void matrixExplosionFrame(uint8_t ring);
// sound.ino
void soundPlay(const Note* notes, uint8_t count);
void startNextNote();
void soundUpdate();
bool soundIsBusy();
bool soundJustPlayed();
void soundStop();
void soundTick();
void soundStart();
void soundAlarm();
void soundFixed();
void soundWrong();
void soundLanded();
void soundWin();
void soundCrash();

// ---------- החומרה ----------
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
TM1637Display     timerDisplay(PIN_TM_CLK, PIN_TM_DIO);
MD_MAX72XX        matrix(MD_MAX72XX::GENERIC_HW, PIN_MATRIX_CS, 1);
Servo             hatchServo;

// ---------- מצב המשחק ----------
GameState     state          = STATE_IDLE;
unsigned long stateStartMs   = 0;            // מתי נכנסנו למצב הנוכחי
unsigned long flightStartMs  = 0;            // מתי התחילה הטיסה
unsigned long flightLengthMs = FLIGHT_TIME_MS;
unsigned long nextTickAt     = 0;            // מתי התקתוק הבא
uint8_t       practiceFault  = FAULT_NONE;   // אימון על תקלה אחת, או FAULT_NONE
int           hp             = HP_FULL;      // חיים, במאיות אחוז
uint8_t       heat           = HEAT_NORMAL;  // חום, באחוזים
bool          cardUsed       = false;        // כרטיס המפקד כבר נתן בונוס?

// ============================================================
void setup() {
  Serial.begin(9600);

  lcd.init();
  lcd.backlight();
  timerDisplay.setBrightness(TIMER_BRIGHTNESS);
  matrix.begin();
  matrix.control(MD_MAX72XX::INTENSITY, MATRIX_INTENSITY);
  hatchServo.attach(PIN_SERVO);
  pinMode(PIN_FAN, OUTPUT);
  sensorsBegin();
  IrReceiver.begin(PIN_IR);   // בלי נורית משוב, כי LED_BUILTIN יושב על D13 של ה-SPI

  goIdle();
}

void loop() {
  soundUpdate();   // מנגן את התו הבא, אם הגיע הזמן
  handleIr();      // נלחץ כפתור בשלט?
  commsUpdate();   // הגיעה הודעה מהמחשב?

  switch (state) {
    case STATE_FLIGHT:  updateFlight();  break;
    case STATE_LANDED:  updateLanded();  break;
    case STATE_SUCCESS: updateSuccess(); break;
    case STATE_CRASHED: updateCrashed(); break;
    default: break;
  }
}

// ============================================================
//  קלט מהשלט
// ============================================================
void handleIr() {
  if (!IrReceiver.decode()) return;
  bool isNec    = IrReceiver.decodedIRData.protocol == NEC;
  bool isRepeat = IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT;
  uint8_t cmd   = IrReceiver.decodedIRData.command;
  IrReceiver.resume();
  if (!isNec || isRepeat) return;  // מתעלמים מרעש ומכפתור שמוחזק לחוץ

  Serial.print(F("# IR 0x"));
  Serial.println(cmd, HEX);
  onKey(cmd);
}

// מחזיר את הספרה של הכפתור, או -1 אם זה לא כפתור ספרה
int8_t irToDigit(uint8_t cmd) {
  const uint8_t codes[10] = { IR_0, IR_1, IR_2, IR_3, IR_4, IR_5, IR_6, IR_7, IR_8, IR_9 };
  for (int8_t d = 0; d < 10; d++) {
    if (codes[d] == cmd) return d;
  }
  return -1;
}

void onKey(uint8_t cmd) {
  if (cmd == IR_RESET) {           // CH מאפס תמיד
    goIdle();
    return;
  }
  int8_t digit = irToDigit(cmd);

  switch (state) {
    case STATE_IDLE:
      if (cmd == IR_PLAY)   startFlight(FLIGHT_TIME_MS, FAULT_NONE);
      else if (digit == 0)  startFlight(DEMO_TIME_MS, FAULT_NONE);
      else if (digit >= 1 && digit <= NUM_FAULTS) startFlight(FLIGHT_TIME_MS, digit - 1);
      break;

    case STATE_FLIGHT:
      if (cmd == IR_PLAY)     onCodeConfirm();
      else if (cmd == IR_EQ)  onCodeDelete();
      else if (digit >= 0)    onFaultDigit(digit);
      break;

    case STATE_LANDED:
      if (!HAS_RFID && digit == 9) openHatch();   // בלי קורא כרטיסים, 9 = הכרטיס
      break;

    case STATE_SUCCESS:
    case STATE_CRASHED:
      if (cmd == IR_PLAY) goIdle();                // PLAY אחרי סוף משחק = חזרה להתחלה
      break;
  }
}

// ============================================================
//  מעברים בין מצבים
// ============================================================
void goIdle() {
  state        = STATE_IDLE;
  stateStartMs = millis();
  soundStop();
  analogWrite(PIN_FAN, 0);
  hatchServo.write(SERVO_LOCKED);

  lcdShowIdle();
  timerShowMs(FLIGHT_TIME_MS, true);
  matrixClear();
  Serial.println(F("IDLE"));
}

// practice = מספר תקלה לאימון, או FAULT_NONE למשחק רגיל
void startFlight(unsigned long lengthMs, uint8_t practice) {
  // הרגע המדויק שבו לחצתן אף פעם לא חוזר על עצמו, אז ממנו מגיעה האקראיות.
  // (לא מפין A3, כי המיקרופון שמחובר אליו נותן כמעט אותו ערך בכל הדלקה)
  randomSeed(micros());

  flightLengthMs = lengthMs;
  practiceFault  = practice;
  hp             = HP_FULL;
  heat           = HEAT_NORMAL;
  cardUsed       = false;
  calibrateLight();
  hatchServo.write(SERVO_LOCKED);

  flightStartMs = millis();
  stateStartMs  = flightStartMs;
  nextTickAt    = flightStartMs + 1000;
  state         = STATE_FLIGHT;
  faultsReset();

  soundStart();
  Serial.print(F("START:"));
  Serial.println(flightLengthMs / 1000);
  sendStatus();
  lcdShowFlight();
  matrixShowHp();
}

void land() {
  faultsReset();                   // כל התקלות נעלמות ברגע הנחיתה
  analogWrite(PIN_FAN, 0);
  state        = STATE_LANDED;
  stateStartMs = millis();
  soundLanded();
  lcdShowLanded();
  matrixShowHp();
  Serial.print(F("LANDED:"));
  Serial.println(hpPercent());
}

void openHatch() {
  state        = STATE_SUCCESS;
  stateStartMs = millis();
  hatchServo.write(SERVO_OPEN);    // הדלת נפתחת!
  soundWin();
  lcdShowWin();
  matrixShowCheck();
  Serial.println(F("OPEN"));
}

void crash() {
  faultsReset();
  state        = STATE_CRASHED;
  stateStartMs = millis();
  analogWrite(PIN_FAN, 255);
  soundCrash();
  lcdShowCrash();
  Serial.println(F("CRASH"));
}

// ============================================================
//  מה קורה בכל סיבוב של loop, לפי המצב
// ============================================================
void updateFlight() {
  unsigned long rem = remainingMs();
  if (rem == 0) {
    land();
    return;
  }

  updateFaults();
  if (state != STATE_FLIGHT) return;   // אולי התרסקנו בדיוק עכשיו

  if (cardPresented()) useCard();

  bool colonOn = ((millis() - flightStartMs) / 500) % 2 == 0;
  timerShowMs(rem, colonOn);
  lcdShowFlight();

  // תקתוק: כל שנייה, ובדקה האחרונה כל חצי שנייה.
  // הצליל עוצר את קליטת השלט, אז אין תקתוק בזמן הקלדת קוד,
  // וגם לא בזמן ספירת מחיאות (המיקרופון היה שומע אותו).
  if ((long)(millis() - nextTickAt) >= 0) {
    nextTickAt += (rem <= FAST_TICK_MS) ? 500UL : 1000UL;
    bool quiet = faultActive(FAULT_CODE) || faultActive(FAULT_LEAK);
    if (!quiet && !soundIsBusy() && IrReceiver.isIdle()) soundTick();
  }
}

void updateLanded() {
  timerShowMs(0, ((millis() - stateStartMs) / 500) % 2 == 0);
  if (cardPresented()) openHatch();
}

void updateSuccess() {
  timerShowMs(0, true);
}

void updateCrashed() {
  unsigned long t = millis() - stateStartMs;
  if (t < 600) matrixExplosionFrame(t / 150);       // 4 טבעות שמתרחבות
  else         matrixShowX(((t / 400) % 2) == 0);   // X מהבהב
  if (t >= CRASH_FAN_MS) analogWrite(PIN_FAN, 0);
}

// ============================================================
//  עזרים
// ============================================================
// מוסיף או מוריד חיים. באימון לא יורדים חיים
void changeHp(int delta) {
  if (delta < 0 && practiceFault != FAULT_NONE) return;
  hp += delta;
  if (hp > HP_FULL) hp = HP_FULL;
  if (hp <= 0) {
    hp = 0;
    sendStatus();
    crash();
  }
}

// מעגלים למעלה, כדי שלא יופיע 0% כשעוד נשארו קצת חיים
uint8_t hpPercent() {
  return (hp + 99) / 100;
}

// כרטיס המפקד באמצע הטיסה: 30% חיים, פעם אחת בלבד
void useCard() {
  if (cardUsed) return;
  cardUsed = true;
  changeHp(CARD_BONUS);
  soundFixed();
  Serial.println(F("CARD"));
  sendStatus();
}

unsigned long remainingMs() {
  unsigned long elapsed = millis() - flightStartMs;
  if (elapsed >= flightLengthMs) return 0;
  return flightLengthMs - elapsed;
}
