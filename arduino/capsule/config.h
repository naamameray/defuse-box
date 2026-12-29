/*
 * config.h — כל ההגדרות של קפסולת הנחיתה במקום אחד
 * ------------------------------------------------------------
 * פינים, קודי השלט, חוקי המשחק וכיול. כשמשהו לא מתאים בחומרה
 * או שהמשחק קשה/קל מדי, משנים כאן ולא בתוך הקוד.
 */
#pragma once
#include <Arduino.h>

// ================== מה כבר מחובר? ==================
// 0 = הרכיב עוד לא מחובר. התקלה שלו נפתרת בלחיצה על הספרה שמופיעה על ה-LCD.
// 1 = הרכיב מחובר, והתקלה נפתרת איתו באמת.
// מתחילות כשהכול 0, ומדליקות רכיב אחד בכל פעם אחרי שבדקתן אותו.
#define HAS_LIGHT     0   // חיישן אור        A2
#define HAS_MIC       0   // מיקרופון + LM358  A3
#define HAS_JOYSTICK  0   // ג'ויסטיק         A0, A1
#define HAS_PC        0   // מחשב שמריץ את pc/mission_control.py (USB או Bluetooth)
#define HAS_RFID      0   // קורא כרטיסים     D9, D10 (רק 3.3V!). כשזה 0, ספרה 9 = הכרטיס

// ================== פינים (לפי מפת הפינים ב-README) ==================
const uint8_t PIN_IR        = 2;    // מקלט IR
const uint8_t PIN_SPEAKER   = 3;    // רמקול דרך 2N2222
const uint8_t PIN_TM_CLK    = 4;    // טיימר TM1637
const uint8_t PIN_TM_DIO    = 5;
const uint8_t PIN_FAN       = 6;    // MOSFET למאוורר (PWM). אפשר להשאיר לא מחובר
const uint8_t PIN_MATRIX_CS = 7;    // מטריצה MAX7219 (DIN=D11, CLK=D13)
const uint8_t PIN_SERVO     = 8;    // דלת החילוץ
const uint8_t PIN_RFID_RST  = 9;
const uint8_t PIN_RFID_SS   = 10;
const uint8_t PIN_JOY_X     = A0;
const uint8_t PIN_JOY_Y     = A1;
const uint8_t PIN_LIGHT     = A2;
const uint8_t PIN_MIC       = A3;
const uint8_t LCD_ADDRESS   = 0x27; // נמדד בבדיקה 00

// ================== קודי השלט (נמדדו בבדיקה 07) ==================
const uint8_t IR_0 = 0x16, IR_1 = 0x0C, IR_2 = 0x18, IR_3 = 0x5E, IR_4 = 0x08;
const uint8_t IR_5 = 0x1C, IR_6 = 0x5A, IR_7 = 0x42, IR_8 = 0x52, IR_9 = 0x4A;
const uint8_t IR_PLAY  = 0x43;  // ⏯  התחלה / אישור       (צפוי, לוודא!)
const uint8_t IR_EQ    = 0x09;  // EQ מחיקה               (צפוי, לוודא!)
const uint8_t IR_RESET = 0x46;  // CH איפוס המשחק          (צפוי, לוודא!)

// ================== התקלות ==================
// המספר של כל תקלה + 1 = הספרה שלה בשלט (LIGHT=1 ... COMMS=6)
enum FaultId : uint8_t {
  FAULT_LIGHT,     // 1: סופת שמש      - פנס או כיסוי
  FAULT_LEAK,      // 2: דליפת לחץ     - סופרים מחיאות
  FAULT_DRIFT,     // 3: סטייה ממסלול  - ג'ויסטיק + מטריצה
  FAULT_CODE,      // 4: שגיאת מערכת   - קוד בשלט (תמיד אמיתי)
  FAULT_HEAT,      // 5: התחממות       - ספרה 5 מפעילה את המאוורר
  FAULT_COMMS,     // 6: תקלת תקשורת   - פקודה קולית למחשב
  NUM_FAULTS,
  FAULT_NONE = 255
};

// שמות להודעות ה-Serial. אותו סדר כמו למעלה!
const char* const FAULT_NAMES[NUM_FAULTS] = {
  "LIGHT", "LEAK", "DRIFT", "CODE", "HEAT", "COMMS"
};

// ================== חוקי המשחק ==================
const unsigned long FLIGHT_TIME_MS      = 5UL * 60UL * 1000UL;  // משימה רגילה: 5 דקות
const unsigned long DEMO_TIME_MS        = 90UL * 1000UL;        // משימה קצרה להצגה: 90 שניות
const unsigned long FAST_TICK_MS        = 60UL * 1000UL;        // בדקה האחרונה התקתוק מאיץ
const unsigned long FIRST_FAULT_MS      = 5000;   // מתי מגיעה התקלה הראשונה
const unsigned long FAULT_GAP_START_MS  = 22000;  // המרווח בין תקלות בהתחלה
const unsigned long FAULT_GAP_END_MS    = 9000;   // המרווח לקראת הנחיתה
const unsigned long DEMO_GAP_START_MS   = 14000;
const unsigned long DEMO_GAP_END_MS     = 8000;
const unsigned long PRACTICE_GAP_MS     = 3000;   // באימון על תקלה אחת
const unsigned long NO_FAULTS_LAST_MS   = 8000;   // בשניות האחרונות אין תקלות חדשות
const uint8_t       MAX_ACTIVE_FAULTS   = 2;

// החיים נשמרים במאיות אחוז: 10000 = 100%
const int           HP_FULL             = 10000;
const int           DRAIN_PER_100MS     = 5;      // כל תקלה פעילה: 5 = חצי אחוז בשנייה
const int           DEMO_DRAIN          = 10;     // במשימה הקצרה: אחוז בשנייה, כדי שאפשר יהיה גם להפסיד
const unsigned long FAULT_LIMIT_MS      = 20000;  // כמה זמן יש לטפל בתקלה לפני קנס
const int           LATE_PENALTY        = 500;    // קנס איחור: 5% (פעם אחת לכל תקלה)
const int           WRONG_PENALTY       = 200;    // קוד שגוי או מספר מחיאות שגוי: 2%
const int           CARD_BONUS          = 3000;   // כרטיס המפקד: 30% (פעם אחת במשחק)

// ================== כיול התקלות ==================
const unsigned long HOLD_MS             = 3000;   // כמה להחזיק (אור, ג'ויסטיק)
// אור: מודדים את אור החדר בתחילת כל משחק, ומשווים אליו באחוזים
const uint8_t       LIGHT_BRIGHT_PCT    = 50;     // "פנס" = חצי הדרך מאור החדר עד המקסימום
const uint8_t       LIGHT_DARK_PCT      = 50;     // "מכוסה" = פחות מחצי מאור החדר
// מיקרופון: את הסף מודדים בבדיקה 11
const int           CLAP_THRESHOLD      = 200;    // כמה הערך צריך לקפוץ כדי להיחשב מחיאה
const unsigned long CLAP_GAP_MS         = 180;    // זמן מינימלי בין שתי מחיאות
const unsigned long CLAP_END_MS         = 1500;   // שקט כזה = סיימתן למחוא
const unsigned long MIC_DEAF_MS         = 80;     // כמה להתעלם מהמיקרופון אחרי צליל שלנו
// ג'ויסטיק: אם הנקודה זזה הפוך, משנים כאן 0 ל-1
#define JOY_SWAP_XY   0
#define JOY_INVERT_X  0
#define JOY_INVERT_Y  0
const int           JOY_DEADZONE        = 150;    // תזוזה קטנה מזו = מנוחה
const int           JOY_SPEED           = 20;     // מהירות הנקודה בידיים שלנו
const int           DRIFT_SPEED         = 4;      // כמה חזק הנקודה "בורחת"
// חום, באחוזים
const uint8_t       HEAT_NORMAL         = 20;
const uint8_t       HEAT_START          = 60;     // החום כשהתקלה מתחילה
const uint8_t       HEAT_SAFE           = 40;     // מתחת לזה התקלה נפתרה
const uint8_t       FAN_PWM_MIN         = 120;    // מתחת לזה המאוורר עלול לא להסתובב (0..255)

// ================== כרטיס המפקד ==================
#define ACCEPT_ANY_CARD 1            // 1 = כל כרטיס מתקבל. אחרי שרושמים UID, משנים ל-0
const uint8_t MASTER_UID[4] = { 0x00, 0x00, 0x00, 0x00 };   // ה-UID מבדיקה 08
const unsigned long RFID_POLL_MS = 300;                     // כל בדיקת כרטיס עוצרת את הקוד ל-25ms

// ================== חומרה ==================
const uint8_t       SERVO_LOCKED     = 0;    // זווית "נעול"
const uint8_t       SERVO_OPEN       = 90;   // זווית "פתוח"
const uint8_t       TIMER_BRIGHTNESS = 5;    // 0..7
const uint8_t       MATRIX_INTENSITY = 2;    // 0..15
const unsigned long CRASH_FAN_MS     = 3000; // כמה זמן המאוורר על מלא בהתרסקות

// ================== טיפוסים משותפים ==================
// (מוגדרים כאן ולא בקבצי ה-.ino כדי שה-IDE לא יתבלבל)
enum GameState : uint8_t {
  STATE_IDLE,      // מחכה ל-PLAY
  STATE_FLIGHT,    // בטיסה: הטיימר רץ ויש תקלות
  STATE_LANDED,    // נחתנו! מחכים לכרטיס המפקד
  STATE_SUCCESS,   // הדלת נפתחה, ניצחון
  STATE_CRASHED    // החיים נגמרו
};

struct Note {
  uint16_t freq;   // הרץ. 0 = שקט
  uint16_t ms;     // משך
};
