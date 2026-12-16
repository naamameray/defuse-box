/*
 * defuse_box.ino — שלד המשחק "נטרלו את הפצצה"
 * ============================================================
 * שלב 3 בפרויקט: משחק מלא שעובד מההתחלה ועד הסוף, אבל
 * המודולים עדיין "מזויפים": כל מודול נפתר בלחיצה על המספר שלו בשלט.
 *
 * איך משחקים בשלד:
 *   ⏯ PLAY          -> מתחילים. הטיימר רץ מ-05:00
 *   הספרה של המודול  -> המודול נפתר (מודול 1 = כפתור 1 וכן הלאה)
 *   ספרה אחרת        -> פסילה ❌  (3 פסילות = פיצוץ)
 *   CH               -> איפוס (לסגור את המכסה לפני כן!)
 *
 * מבנה הקוד (כל קובץ הוא לשונית ב-IDE):
 *   defuse_box.ino  - מכונת המצבים: התחלה, פתרון, פסילה, ניצחון, פיצוץ
 *   config.h        - פינים, קודי שלט וחוקי המשחק
 *   display.ino     - LCD, טיימר ומטריצה
 *   sound.ino       - צלילים ברקע (בלי delay)
 *
 * הודעות ל-Serial (9600) לפי docs/protocol.md.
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

// ---------- רשימת הפונקציות מכל הלשוניות ----------
// (ה-IDE יודע להוסיף אותן לבד, אבל כשהן כתובות במפורש אין הפתעות)
void setup();
void loop();
void handleIr();
int8_t irToDigit(uint8_t cmd);
void onKey(uint8_t cmd);
void goIdle();
void startGame();
void solveModule();
void addStrike();
void defuse();
void explode();
void updatePlaying();
void updateDefused();
void updateExploded();
unsigned long remainingMs();
void formatTime(unsigned long ms, char* buf);
void makeSerialNumber();
// display.ino
void lcdLine(uint8_t row, const char* text);
void lcdShowIdle();
void lcdShowStatus();
void lcdShowWin(unsigned long remaining);
void lcdShowBoom();
void timerShowMs(unsigned long ms, bool colonOn);
void timerBlank();
void matrixDraw(const uint8_t rows[8], int patternId);
void matrixClear();
void matrixShowProgress();
void matrixShowCheck();
void matrixShowX(bool on);
void matrixExplosionFrame(uint8_t ring);
// sound.ino
void soundPlay(const Note* notes, uint8_t count);
void startNextNote();
void soundUpdate();
bool soundIsBusy();
void soundStop();
void soundTick();
void soundStart();
void soundSolved();
void soundStrike();
void soundWin();
void soundBoom();

// ---------- החומרה ----------
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
TM1637Display     timerDisplay(PIN_TM_CLK, PIN_TM_DIO);
MD_MAX72XX        matrix(MD_MAX72XX::GENERIC_HW, PIN_MATRIX_CS, 1);
Servo             lockServo;

// ---------- מצב המשחק ----------
GameState     state            = STATE_IDLE;
unsigned long gameStartMs      = 0;   // מתי התחיל המשחק
unsigned long stateStartMs     = 0;   // מתי נכנסנו למצב הנוכחי
unsigned long frozenRemainingMs = 0;  // הזמן שנשאר ברגע הניצחון
unsigned long nextTickAt       = 0;   // מתי התקתוק הבא
unsigned long fanOffAt         = 0;   // מתי לכבות את המאוורר (0 = כבוי)
uint8_t       currentModule    = 0;   // 0..5 = המודול שצריך לפתור עכשיו
uint8_t       strikes          = 0;   // מספר הפסילות
char          serialNumber[7];        // למשל "K7B-42"

// ============================================================
void setup() {
  Serial.begin(9600);

  lcd.init();
  lcd.backlight();
  timerDisplay.setBrightness(TIMER_BRIGHTNESS);
  matrix.begin();
  matrix.control(MD_MAX72XX::INTENSITY, MATRIX_INTENSITY);
  lockServo.attach(PIN_SERVO);
  pinMode(PIN_FAN, OUTPUT);
  digitalWrite(PIN_FAN, LOW);

  // DISABLE_LED_FEEDBACK: הנורית L יושבת על D13, שמשמש את המטריצה
  IrReceiver.begin(PIN_IR);   // בלי נורית משוב (LED_BUILTIN יושב על D13)
  randomSeed(analogRead(PIN_RANDOM));

  goIdle();
}

void loop() {
  soundUpdate();   // מנגן את הצליל הבא בתור, אם הגיע הזמן
  handleIr();      // בודק אם נלחץ כפתור בשלט

  switch (state) {
    case STATE_PLAYING:  updatePlaying();  break;
    case STATE_DEFUSED:  updateDefused();  break;
    case STATE_EXPLODED: updateExploded(); break;
    default: break;
  }

  if (fanOffAt != 0 && (long)(millis() - fanOffAt) >= 0) {
    digitalWrite(PIN_FAN, LOW);
    fanOffAt = 0;
  }
}

// ============================================================
//  קלט מהשלט
// ============================================================
void handleIr() {
  if (!IrReceiver.decode()) return;
  bool isRepeat = IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT;
  uint8_t cmd   = IrReceiver.decodedIRData.command;
  IrReceiver.resume();
  if (isRepeat) return;            // מתעלמים מכפתור שמוחזק לחוץ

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

  switch (state) {
    case STATE_IDLE:
      if (cmd == IR_PLAY) startGame();
      break;

    case STATE_PLAYING: {
      int8_t digit = irToDigit(cmd);
      if (digit < 0) return;                       // כפתור שאינו ספרה - לא עושה כלום
      if (digit == currentModule + 1) solveModule(); // השלד: הספרה הנכונה פותרת
      else                            addStrike();
      break;
    }

    case STATE_DEFUSED:
    case STATE_EXPLODED:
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
  digitalWrite(PIN_FAN, LOW);
  fanOffAt = 0;
  lockServo.write(SERVO_LOCKED);

  lcdShowIdle();
  timerShowMs(GAME_TIME_MS, true);
  matrixClear();
  Serial.println(F("IDLE"));
}

void startGame() {
  makeSerialNumber();
  strikes       = 0;
  currentModule = 0;
  gameStartMs   = millis();
  stateStartMs  = gameStartMs;
  nextTickAt    = gameStartMs + 1000;
  state         = STATE_PLAYING;
  lockServo.write(SERVO_LOCKED);

  soundStart();
  lcdShowStatus();
  matrixShowProgress();

  Serial.print(F("START:"));
  Serial.println(serialNumber);
  Serial.println(F("STAGE:1"));
}

void solveModule() {
  currentModule++;
  Serial.print(F("SOLVED:"));
  Serial.println(currentModule);

  if (currentModule >= NUM_MODULES) {
    defuse();
    return;
  }
  soundSolved();
  lcdShowStatus();
  matrixShowProgress();
  Serial.print(F("STAGE:"));
  Serial.println(currentModule + 1);
}

void addStrike() {
  strikes++;
  Serial.print(F("STRIKE:"));
  Serial.println(strikes);

  if (strikes >= MAX_STRIKES) {
    explode();
    return;
  }
  soundStrike();
  lcdShowStatus();
  matrixShowProgress();
}

void defuse() {
  frozenRemainingMs = remainingMs();
  state        = STATE_DEFUSED;
  stateStartMs = millis();
  lockServo.write(SERVO_OPEN);     // המכסה נפתח!

  soundWin();
  lcdShowWin(frozenRemainingMs);
  matrixShowCheck();

  char buf[6];
  formatTime(frozenRemainingMs, buf);
  Serial.print(F("WIN:"));
  Serial.println(buf);
}

void explode() {
  state        = STATE_EXPLODED;
  stateStartMs = millis();
  digitalWrite(PIN_FAN, HIGH);     // קונפטי! (כשהמאוורר יחובר)
  fanOffAt = millis() + FAN_ON_MS;

  soundBoom();
  lcdShowBoom();
  Serial.println(F("BOOM"));
}

// ============================================================
//  מה קורה בכל סיבוב של loop, לפי המצב
// ============================================================
void updatePlaying() {
  unsigned long rem = remainingMs();
  if (rem == 0) {
    explode();
    return;
  }

  bool colonOn = ((millis() - gameStartMs) / 500) % 2 == 0;
  timerShowMs(rem, colonOn);

  // תקתוק: כל שנייה, ובדקה האחרונה כל חצי שנייה
  if ((long)(millis() - nextTickAt) >= 0) {
    if (!soundIsBusy()) soundTick();
    nextTickAt += (rem <= FAST_TICK_MS) ? 500UL : 1000UL;
  }
}

void updateDefused() {
  // הזמן שנשאר מהבהב על הטיימר
  bool visible = ((millis() - stateStartMs) / 500) % 2 == 0;
  if (visible) timerShowMs(frozenRemainingMs, true);
  else         timerBlank();
}

void updateExploded() {
  unsigned long t = millis() - stateStartMs;
  if (t < 600) matrixExplosionFrame(t / 150);       // 4 טבעות שמתרחבות
  else         matrixShowX(((t / 400) % 2) == 0);   // X מהבהב
  timerShowMs(0, ((t / 500) % 2) == 0);
}

// ============================================================
//  עזרים
// ============================================================
unsigned long remainingMs() {
  unsigned long elapsed = millis() - gameStartMs;
  if (elapsed >= GAME_TIME_MS) return 0;
  return GAME_TIME_MS - elapsed;
}

// כותב זמן בפורמט mm:ss לתוך buf (6 תווים כולל סוף מחרוזת)
void formatTime(unsigned long ms, char* buf) {
  unsigned long totalSec = (ms + 999) / 1000;  // עיגול למעלה: 05:00 ולא 04:59 בהתחלה
  snprintf(buf, 6, "%02u:%02u", (unsigned)(totalSec / 60), (unsigned)(totalSec % 60));
}

// מספר סידורי אקראי בפורמט: אות-ספרה-אות-מקף-ספרה-ספרה, למשל K7B-42
void makeSerialNumber() {
  serialNumber[0] = 'A' + random(26);
  serialNumber[1] = '0' + random(10);
  serialNumber[2] = 'A' + random(26);
  serialNumber[3] = '-';
  serialNumber[4] = '0' + random(10);
  serialNumber[5] = '0' + random(10);
  serialNumber[6] = '\0';
}
