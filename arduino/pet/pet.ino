/*
 * pet.ino — חיית המחמד האלקטרונית
 * ============================================================
 * חיה עם פרצוף על המטריצה. בכל פעם היא צריכה משהו אחר: אוכל,
 * קירור, שינה, קצב, משחק, תרופה או יחס. כשמטפלים בה היא גדלה
 * מתינוקת לילדה ולבוגרת, וכשמתעלמים ממנה מצב הרוח יורד.
 * הטיימר מראה את הגיל שלה.
 *
 * כפתורים כשיש ביצה על המסך:
 *   ⏯ PLAY  -> החיה בוקעת, משחק מלא
 *   0        -> משחק קצר להצגה: כל 7 הצרכים, פעם אחת כל אחד
 *   1 עד 7   -> אימון על צורך אחד, בלי ירידת מצב רוח. מצוין לבדיקת רכיב!
 * בכל רגע:
 *   CH       -> ביצה חדשה
 *
 * מבנה הקוד (כל קובץ הוא לשונית ב-IDE):
 *   pet.ino      - מכונת המצבים: ביצה, חיים, בוגרת, עזבה
 *   config.h     - פינים, מה מחובר, חוקי המשחק וכיול
 *   needs.ino    - הגרלת הצרכים והטיפול בכל אחד
 *   sensors.ino  - קריאת החיישנים: אור, מיקרופון, ג'ויסטיק, כרטיס
 *   comms.ino    - הודעות מהמחשב ואליו
 *   display.ino  - LCD, טיימר ופרצופים על המטריצה
 *   sound.ino    - צלילים ברקע (בלי delay)
 *
 * הודעות ל-Serial (38400, המהירות של מודול ה-Bluetooth) לפי docs/protocol.md.
 * שורות שמתחילות ב-# הן הודעות דיבאג בלבד.
 */
#include <Wire.h>
#include <SPI.h>
#include <LiquidCrystal_I2C.h>
#include <TM1637Display.h>
#include <MD_MAX72xx.h>
#include <Servo.h>
#include <EEPROM.h>           // זיכרון שנשמר גם אחרי ניתוק מהחשמל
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
void goEgg();
void hatch(bool demo, uint8_t practice);
void updateAlive();
void growUp();
void updateGrown();
void leave();
void updateGone();
void changeMood(int delta);
uint8_t moodPercent();
bool isKid();
void openDoorForFood();
void doorBegin();
void doorMoveTo(uint8_t angle);
void doorUpdate();
// needs.ino
void needsReset();
bool needActive(uint8_t n);
uint8_t activeCount();
bool needIsReal(uint8_t n);
bool needUsesRemote(uint8_t n);
bool canCoexist(uint8_t a, uint8_t b);
unsigned long needGap();
void pickNeed();
void startNeed(uint8_t n);
void careFor(uint8_t n);
void updateNeeds();
void updateMoodDrain();
void updateSleep();
void updateMusic();
void updatePlay();
void newTreat();
void updateHeat();
void onNeedDigit(uint8_t digit);
void onCodeConfirm();
void onCodeDelete();
void onVoiceResult(bool ok);
void needText(uint8_t n, char* line);
// sensors.ino
void sensorsBegin();
void calibrateLight();
bool isDark();
void micReset();
bool clapHeard();
int joystickAxis(bool vertical);
bool cardPresented();
// comms.ino
void commsUpdate();
void commsHandleLine(const char* line);
void sendNeed(const __FlashStringHelper* prefix, uint8_t n);
void sendStatus();
void askForVoice();
// display.ino
void lcdLine(uint8_t row, const char* text);
void lcdLineF(uint8_t row, const __FlashStringHelper* text);
void lcdShowAlive();
void lcdFocus(uint8_t n);
void timerShowAge(unsigned long ms, bool colonOn);
void matrixDraw(const uint8_t rows[8]);
void showFace(uint8_t face);
void showAliveFace();
void showReaction(bool dance);
void matrixShowTreat(uint8_t row, uint8_t col, uint8_t treatRow, uint8_t treatCol);
// sound.ino
void soundPlay(const Note* notes, uint8_t count);
void startNextNote();
void soundUpdate();
bool soundJustPlayed();
void soundStop();
void soundHatch();
void soundNeed();
void soundCared();
void soundDance();
void soundCatch();
void soundWrong();
void soundGrow();
void soundWin();
void soundBye();

// ---------- החומרה ----------
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
TM1637Display     timerDisplay(PIN_TM_CLK, PIN_TM_DIO);
MD_MAX72XX        matrix(MD_MAX72XX::GENERIC_HW, PIN_MATRIX_CS, 1);
Servo             doorServo;

// ---------- הדלת ----------
// הסרוו זז לאט ונכבה כשהוא מגיע, כדי שלא ימשוך הרבה זרם בבת אחת
const uint8_t       DOOR_STEP_MS   = 15;     // כל כמה זמן זזים מעלה אחת (90 מעלות = 1.35 שניות)
const unsigned long DOOR_SETTLE_MS = 300;    // כמה לחכות בסוף לפני שמכבים את הסרוו
const int           DOOR_EEPROM    = 0;      // כאן רשום אם הדלת נשארה פתוחה
const uint8_t       DOOR_WAS_OPEN  = 1;
uint8_t       doorAngle      = DOOR_CLOSED;  // איפה הדלת עכשיו
uint8_t       doorTarget     = DOOR_CLOSED;  // לאן היא צריכה להגיע
unsigned long doorStepMs     = 0;            // מתי זזה בפעם האחרונה

// ---------- מצב המשחק ----------
GameState     state          = STATE_EGG;
unsigned long stateStartMs   = 0;            // מתי נכנסנו למצב הנוכחי
unsigned long finalAgeMs     = 0;            // הגיל בסוף המשחק
unsigned long doorOpenedMs   = 0;
bool          doorOpen       = false;        // הדלת פתוחה לאכילה?
bool          demoMode       = false;        // משחק קצר להצגה
uint8_t       practiceNeed   = NEED_NONE;    // אימון על צורך אחד, או NEED_NONE
int           mood           = MOOD_FULL;    // מצב רוח, במאיות אחוז
uint8_t       heat           = HEAT_NORMAL;  // חום, באחוזים
uint8_t       cares          = 0;            // בכמה צרכים כבר טיפלנו

// ============================================================
void setup() {
  Serial.begin(38400);   // חייב להיות זהה למהירות של ה-HC-05 ושל pet_monitor.py
  Serial.println(F("# boot"));   // מופיע רק כשהארדואינו נדלק או התאפס, ולא אחרי CH

  lcd.init();
  lcd.backlight();
  timerDisplay.setBrightness(TIMER_BRIGHTNESS);
  matrix.begin();
  matrix.control(MD_MAX72XX::INTENSITY, MATRIX_INTENSITY);
  doorBegin();
  pinMode(PIN_FAN, OUTPUT);
  sensorsBegin();
  IrReceiver.begin(PIN_IR);   // בלי נורית משוב, כי LED_BUILTIN יושב על D13 של ה-SPI

  goEgg();
}

void loop() {
  soundUpdate();   // מנגן את התו הבא, אם הגיע הזמן
  handleIr();      // נלחץ כפתור בשלט?
  commsUpdate();   // הגיעה הודעה מהמחשב?
  doorUpdate();    // הדלת זזה? עוד צעד קטן

  switch (state) {
    case STATE_ALIVE: updateAlive(); break;
    case STATE_GROWN: updateGrown(); break;
    case STATE_GONE:  updateGone();  break;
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
  if (cmd == IR_RESET) {           // CH = ביצה חדשה, תמיד
    goEgg();
    return;
  }
  int8_t digit = irToDigit(cmd);

  switch (state) {
    case STATE_EGG:
      if (cmd == IR_PLAY)   hatch(false, NEED_NONE);
      else if (digit == 0)  hatch(true, NEED_NONE);
      else if (digit >= 1 && digit <= NUM_NEEDS) hatch(false, digit - 1);
      break;

    case STATE_ALIVE:
      if (cmd == IR_PLAY)     onCodeConfirm();
      else if (cmd == IR_EQ)  onCodeDelete();
      else if (digit >= 0)    onNeedDigit(digit);
      break;

    case STATE_GROWN:
    case STATE_GONE:
      if (cmd == IR_PLAY) goEgg();
      break;
  }
}

// ============================================================
//  מעברים בין מצבים
// ============================================================
void goEgg() {
  state        = STATE_EGG;
  stateStartMs = millis();
  soundStop();
  analogWrite(PIN_FAN, 0);
  doorMoveTo(DOOR_CLOSED);
  doorOpen = false;

  lcdLineF(0, F(" ELECTRONIC PET"));
  lcdLineF(1, F("PLAY=go   0=demo"));
  timerShowAge(0, true);
  showFace(FACE_EGG);
  Serial.println(F("EGG"));
}

// practice = מספר צורך לאימון, או NEED_NONE למשחק רגיל
void hatch(bool demo, uint8_t practice) {
  // הרגע המדויק שבו לחצתן אף פעם לא חוזר על עצמו, אז ממנו מגיעה האקראיות
  randomSeed(micros());

  demoMode     = demo;
  practiceNeed = practice;
  mood         = MOOD_FULL;
  heat         = HEAT_NORMAL;
  cares        = 0;
  calibrateLight();

  state        = STATE_ALIVE;
  stateStartMs = millis();
  needsReset();

  soundHatch();
  Serial.println(demo ? F("BORN:DEMO") : F("BORN:FULL"));
  sendStatus();
}

// היא גדלה והגיעה לסוף הדרך: ניצחון!
void growUp() {
  finalAgeMs   = millis() - stateStartMs;
  needsReset();
  analogWrite(PIN_FAN, 0);
  state        = STATE_GROWN;
  stateStartMs = millis();
  doorMoveTo(DOOR_OPEN);          // יוצאת מהבית לעולם
  soundWin();
  lcdLineF(0, F("I AM GROWN UP!"));
  lcdLineF(1, F("THANK YOU  <3"));
  Serial.print(F("GROWN:"));
  Serial.println(moodPercent());
}

// מצב הרוח נגמר, והיא הלכה לחפש בית אחר
void leave() {
  finalAgeMs   = millis() - stateStartMs;
  needsReset();
  analogWrite(PIN_FAN, 0);
  state        = STATE_GONE;
  stateStartMs = millis();
  doorMoveTo(DOOR_OPEN);
  soundBye();
  lcdLineF(0, F("YOUR PET LEFT :("));
  lcdLineF(1, F("PLAY = new egg"));
  Serial.println(F("GONE"));
}

// ============================================================
//  מה קורה בכל סיבוב של loop, לפי המצב
// ============================================================
void updateAlive() {
  updateNeeds();
  if (state != STATE_ALIVE) return;    // אולי היא גדלה או עזבה בדיוק עכשיו

  if (cardPresented()) careFor(NEED_FOOD);
  if (state != STATE_ALIVE) return;

  if (doorOpen && millis() - doorOpenedMs >= EATING_MS) {
    doorMoveTo(DOOR_CLOSED);          // סיימה לאכול
    doorOpen = false;
  }

  unsigned long age = millis() - stateStartMs;
  timerShowAge(age, (age / 500) % 2 == 0);
  lcdShowAlive();
  // בזמן המשחק עם הג'ויסטיק המטריצה היא לוח המשחק, ולא פרצוף
  if (!(HAS_JOYSTICK && needActive(NEED_PLAY))) showAliveFace();
}

void updateGrown() {
  timerShowAge(finalAgeMs, true);
  // רוקדת ושולחת לבבות
  switch (((millis() - stateStartMs) / 400) % 4) {
    case 0:  showFace(FACE_DANCE_L); break;
    case 2:  showFace(FACE_DANCE_R); break;
    default: showFace(FACE_HEART);   break;
  }
}

void updateGone() {
  timerShowAge(finalAgeMs, true);
  showFace(millis() - stateStartMs < 3000 ? FACE_SAD : FACE_EMPTY);
}

// ============================================================
//  עזרים
// ============================================================
// מוסיף או מוריד מצב רוח. באימון הוא לא יורד
void changeMood(int delta) {
  if (delta < 0 && practiceNeed != NEED_NONE) return;
  mood += delta;
  if (mood > MOOD_FULL) mood = MOOD_FULL;
  if (mood <= 0) {
    mood = 0;
    sendStatus();
    leave();
  }
}

// מעגלים למעלה, כדי שלא יופיע 0% כשעוד נשאר קצת
uint8_t moodPercent() {
  return (mood + 99) / 100;
}

bool isKid() {
  return cares >= (demoMode ? DEMO_KID_AT : KID_AT);
}

void openDoorForFood() {
  doorMoveTo(DOOR_OPEN);
  doorOpen     = true;
  doorOpenedMs = millis();
}

// ============================================================
//  הדלת: תנועה איטית ברקע, בלי delay
// ============================================================
// בהדלקה הסרוו נשאר כבוי. הוא יזוז רק אם הדלת נשארה פתוחה לפני שהלוח התאפס
void doorBegin() {
  pinMode(PIN_SERVO, OUTPUT);
  digitalWrite(PIN_SERVO, LOW);
  if (EEPROM.read(DOOR_EEPROM) == DOOR_WAS_OPEN) doorAngle = doorTarget = DOOR_OPEN;
}

// רק קובעת לאן להגיע. את התנועה עצמה עושה doorUpdate()
void doorMoveTo(uint8_t angle) {
  if (angle == doorTarget) return;       // כבר שם, או כבר בדרך
  doorTarget = angle;
  if (angle == DOOR_OPEN) {
    EEPROM.update(DOOR_EEPROM, DOOR_WAS_OPEN);
    Serial.println(F("# door opening"));
  } else {
    Serial.println(F("# door closing"));
  }
  if (!doorServo.attached()) {
    doorServo.write(doorAngle);          // קודם הזווית הנוכחית, כדי שלא יקפוץ כשהוא נדלק
    doorServo.attach(PIN_SERVO);
  }
  doorStepMs = millis();
}

void doorUpdate() {
  if (!doorServo.attached()) return;

  if (doorAngle != doorTarget) {
    if (millis() - doorStepMs < DOOR_STEP_MS) return;
    doorStepMs = millis();
    if (doorAngle < doorTarget) doorAngle++;
    else                        doorAngle--;
    doorServo.write(doorAngle);
    return;
  }

  // הגיעה. מכבים רק בין שני פולסים, כי פולס חתוך היה מקפיץ את הסרוו
  if (millis() - doorStepMs >= DOOR_SETTLE_MS && digitalRead(PIN_SERVO) == LOW) {
    doorServo.detach();
    if (doorAngle == DOOR_CLOSED) EEPROM.update(DOOR_EEPROM, 0);
    Serial.println(F("# door done"));
  }
}
