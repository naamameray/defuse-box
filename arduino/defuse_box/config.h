/*
 * config.h — כל ההגדרות של הפצצה במקום אחד
 * ------------------------------------------------------------
 * פינים, קודי השלט, זמנים וזוויות. כשמשהו לא מתאים בחומרה,
 * משנים כאן ולא בתוך הקוד.
 */
#pragma once
#include <Arduino.h>

// ================== פינים (לפי מפת הפינים ב-README) ==================
const uint8_t PIN_IR        = 2;    // מקלט IR
const uint8_t PIN_SPEAKER   = 3;    // רמקול דרך 2N2222
const uint8_t PIN_TM_CLK    = 4;    // טיימר TM1637
const uint8_t PIN_TM_DIO    = 5;
const uint8_t PIN_FAN       = 6;    // MOSFET למאוורר (שלב הבונוס). אפשר להשאיר לא מחובר
const uint8_t PIN_MATRIX_CS = 7;    // מטריצה MAX7219 (DIN=D11, CLK=D13)
const uint8_t PIN_SERVO     = 8;    // מנעול המכסה
const uint8_t PIN_RANDOM    = A3;   // פין "רועש" לאקראיות (כאן יחובר המיקרופון בהמשך)
const uint8_t LCD_ADDRESS   = 0x27; // נמדד בבדיקה 00

// ================== קודי השלט (נמדדו בבדיקה 07) ==================
const uint8_t IR_0 = 0x16, IR_1 = 0x0C, IR_2 = 0x18, IR_3 = 0x5E, IR_4 = 0x08;
const uint8_t IR_5 = 0x1C, IR_6 = 0x5A, IR_7 = 0x42, IR_8 = 0x52, IR_9 = 0x4A;
const uint8_t IR_PLAY  = 0x43;  // ⏯  התחלה / אישור       (צפוי, לוודא!)
const uint8_t IR_EQ    = 0x09;  // EQ מחיקה               (צפוי, לוודא!)
const uint8_t IR_RESET = 0x46;  // CH איפוס המשחק          (צפוי, לוודא!)

// ================== חוקי המשחק ==================
const unsigned long GAME_TIME_MS  = 5UL * 60UL * 1000UL;  // 5 דקות
const unsigned long FAST_TICK_MS  = 60UL * 1000UL;        // בדקה האחרונה התקתוק מאיץ
const uint8_t       MAX_STRIKES   = 3;                    // 3 פסילות = פיצוץ
const uint8_t       NUM_MODULES   = 6;

// שמות המודולים כפי שיופיעו על ה-LCD (עד 7 תווים, אנגלית בלבד)
const char* const MODULE_NAMES[NUM_MODULES] = {
  "LIGHT", "RHYTHM", "MAZE", "CODE", "CARD", "WORD"
};

// ================== חומרה ==================
const uint8_t       SERVO_LOCKED     = 0;    // זווית "נעול"
const uint8_t       SERVO_OPEN       = 90;   // זווית "פתוח"
const uint8_t       TIMER_BRIGHTNESS = 5;    // 0..7
const uint8_t       MATRIX_INTENSITY = 2;    // 0..15
const unsigned long FAN_ON_MS        = 3000; // כמה זמן המאוורר עובד בפיצוץ

// ================== טיפוסים משותפים ==================
// (מוגדרים כאן ולא בקבצי ה-.ino כדי שה-IDE לא יתבלבל)
enum GameState {
  STATE_IDLE,      // מחכה ל-PLAY
  STATE_PLAYING,   // הטיימר רץ
  STATE_DEFUSED,   // ניצחון
  STATE_EXPLODED   // פיצוץ
};

struct Note {
  uint16_t freq;   // הרץ. 0 = שקט
  uint16_t ms;     // משך
};
