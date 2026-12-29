/*
 * config.h — כל ההגדרות של חיית המחמד במקום אחד
 * ------------------------------------------------------------
 * פינים, קודי השלט, חוקים וכיול. כשמשהו לא מתאים בחומרה
 * או שהמשחק קשה/קל מדי, משנים כאן ולא בתוך הקוד.
 */
#pragma once
#include <Arduino.h>

// ================== מה כבר מחובר? ==================
// 0 = הרכיב עוד לא מחובר. הצורך שלו נפתר בלחיצה על הספרה שמופיעה על ה-LCD.
// 1 = הרכיב מחובר, והצורך נפתר איתו באמת.
// ככה זה מחובר ועובד אצלנו מ-29.12.2026. רכיב עושה בעיות? מחזירות אותו ל-0, והחיה עדיין שלמה.
#define HAS_LIGHT     1   // חיישן אור         A2
#define HAS_MIC       1   // מיקרופון ישיר      A3 (בלי מגבר, ראו README)
#define HAS_JOYSTICK  1   // ג'ויסטיק          A0, A1
#define HAS_PC        1   // מחשב שמריץ את pc/pet_monitor.py (USB או Bluetooth)
#define HAS_RFID      0   // קורא כרטיסים (רק 3.3V!). לא חובה: האכלה עובדת תמיד גם בשלט

// ================== פינים (לפי מפת הפינים ב-README) ==================
const uint8_t PIN_IR        = 2;    // מקלט IR
const uint8_t PIN_SPEAKER   = 3;    // רמקול דרך 2N2222
const uint8_t PIN_TM_CLK    = 4;    // טיימר TM1637
const uint8_t PIN_TM_DIO    = 5;
const uint8_t PIN_FAN       = 6;    // MOSFET למאוורר (PWM). אפשר להשאיר לא מחובר
const uint8_t PIN_MATRIX_CS = 7;    // מטריצה MAX7219 (DIN=D11, CLK=D13)
const uint8_t PIN_SERVO     = 8;    // הדלת של הבית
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
const uint8_t IR_RESET = 0x46;  // CH ביצה חדשה            (צפוי, לוודא!)

// ================== הצרכים של החיה ==================
// המספר של כל צורך + 1 = הספרה שלו בשלט (FOOD=1 ... LOVE=7)
enum NeedId : uint8_t {
  NEED_FOOD,       // 1: רעבה      - ספרה 1, או כרטיס אוכל (RFID)
  NEED_COOL,       // 2: חם לה     - ספרה 2 מפעילה את המאוורר
  NEED_SLEEP,      // 3: עייפה     - מכסים את חיישן האור
  NEED_MUSIC,      // 4: רוצה קצב  - מוחאים כפיים
  NEED_PLAY,       // 5: משועממת   - תופסים חטיפים עם הג'ויסטיק
  NEED_MEDICINE,   // 6: חולה      - קוד התרופה בשלט (תמיד אמיתי)
  NEED_LOVE,       // 7: רוצה יחס  - פקודה קולית דרך המחשב
  NUM_NEEDS,
  NEED_NONE = 255
};

// שמות ל-LCD ולהודעות ה-Serial. אותו סדר כמו למעלה!
const char* const NEED_NAMES[NUM_NEEDS] = {
  "HUNGRY", "HOT", "SLEEPY", "MUSIC", "BORED", "SICK", "LOVE"
};

// ================== חוקי המשחק ==================
// בכל פעם שמטפלים בצורך החיה מתקדמת. כל הצרכים מגיעים פעם אחת לפני שמשהו חוזר.
const uint8_t       KID_AT              = 7;      // אחרי כמה טיפולים היא ילדה
const uint8_t       ADULT_AT            = 14;     //                   בוגרת (ניצחון!)
const uint8_t       DEMO_KID_AT         = 3;      // במשחק הקצר להצגה
const uint8_t       DEMO_ADULT_AT       = 7;      // 7 = כל צורך מופיע בדיוק פעם אחת
const unsigned long FIRST_NEED_MS       = 5000;   // מתי מגיע הצורך הראשון
const unsigned long BABY_GAP_MS         = 18000;  // המרווח בין צרכים כשהיא תינוקת
const unsigned long KID_GAP_MS          = 12000;  //                    כשהיא ילדה
const unsigned long DEMO_GAP_MS         = 9000;   // במשחק הקצר
const unsigned long PRACTICE_GAP_MS     = 3000;   // באימון על צורך אחד
const uint8_t       MAX_ACTIVE_NEEDS    = 2;

// מצב הרוח נשמר במאיות אחוז: 10000 = 100%
const int           MOOD_FULL           = 10000;
const int           DRAIN_PER_100MS     = 5;      // כל צורך פעיל: 5 = חצי אחוז בשנייה
const int           DEMO_DRAIN          = 10;     // במשחק הקצר: אחוז בשנייה
const unsigned long NEED_LIMIT_MS       = 20000;  // כמה זמן היא מחכה בסבלנות
const int           LATE_PENALTY        = 500;    // ואם מאחרים: 5% (פעם אחת לכל צורך)
const int           WRONG_PENALTY       = 200;    // תרופה או קצב לא נכונים: 2%
const int           CARE_BONUS          = 500;    // כל טיפול משמח אותה: 5%

// ================== כיול הצרכים ==================
const unsigned long SLEEP_HOLD_MS       = 3000;   // כמה זמן חושך עד שהיא נרדמת
const uint8_t       LIGHT_DARK_PCT      = 50;     // "חושך" = פחות מחצי מאור החדר
// מיקרופון: את הסף מודדים בבדיקה 11
const int           CLAP_THRESHOLD      = 60;     // כמה הערך צריך לקפוץ כדי להיחשב מחיאה (בשקט: 30-40)
const unsigned long CLAP_GAP_MS         = 180;    // זמן מינימלי בין שתי מחיאות
const unsigned long CLAP_END_MS         = 1500;   // שקט כזה = סיימתן למחוא
const unsigned long MIC_DEAF_MS         = 80;     // כמה להתעלם מהמיקרופון אחרי צליל שלנו
// ג'ויסטיק: אם הנקודה זזה הפוך, משנים כאן 0 ל-1
#define JOY_SWAP_XY   0   // 0,0,0 נכון כשהפינים של הג'ויסטיק למטה
#define JOY_INVERT_X  0
#define JOY_INVERT_Y  0
const int           JOY_DEADZONE        = 150;    // תזוזה קטנה מזו = מנוחה
const int           JOY_SPEED           = 30;     // מהירות הנקודה
const uint8_t       TREATS_TO_CATCH     = 3;
// חום, באחוזים
const uint8_t       HEAT_NORMAL         = 20;
const uint8_t       HEAT_START          = 60;     // החום כשהצורך מתחיל
const uint8_t       HEAT_SAFE           = 40;     // מתחת לזה כבר נעים לה
const uint8_t       FAN_PWM_MIN         = 120;    // המאוורר נעצר ב-30, אבל כדי להתחיל להסתובב צריך יותר (0..255)

// ================== כרטיס האוכל (רק אם HAS_RFID = 1) ==================
#define ACCEPT_ANY_CARD 1            // 1 = כל כרטיס הוא אוכל. אחרי שרושמים UID, אפשר לשנות ל-0
const uint8_t FOOD_UID[4] = { 0x00, 0x00, 0x00, 0x00 };     // ה-UID מבדיקה 08
const unsigned long RFID_POLL_MS = 300;                     // כל בדיקת כרטיס עוצרת את הקוד ל-25ms

// ================== חומרה ==================
const uint8_t       DOOR_CLOSED      = 0;    // זוויות הסרוו
const uint8_t       DOOR_OPEN        = 90;
const unsigned long EATING_MS        = 3000; // כמה זמן הדלת פתוחה כשהיא אוכלת
const unsigned long REACTION_MS      = 2000; // כמה זמן היא מראה שהיא שמחה
const uint8_t       TIMER_BRIGHTNESS = 5;    // 0..7
const uint8_t       MATRIX_INTENSITY = 2;    // 0..15

// ================== טיפוסים משותפים ==================
// (מוגדרים כאן ולא בקבצי ה-.ino כדי שה-IDE לא יתבלבל)
enum GameState : uint8_t {
  STATE_EGG,       // ביצה, מחכה ל-PLAY
  STATE_ALIVE,     // החיה חיה: יש צרכים ומצב רוח
  STATE_GROWN,     // היא בוגרת ומאושרת, ניצחון
  STATE_GONE       // מצב הרוח הגיע ל-0 והיא עזבה
};

enum FaceId : uint8_t {
  FACE_EGG, FACE_CRACK, FACE_HAPPY, FACE_OK, FACE_SAD, FACE_HUNGRY, FACE_EATING,
  FACE_HOT, FACE_SLEEPY, FACE_MUSIC, FACE_BORED, FACE_SICK, FACE_HEART,
  FACE_DANCE_L, FACE_DANCE_R, FACE_EMPTY
};

struct Note {
  uint16_t freq;   // הרץ. 0 = שקט
  uint16_t ms;     // משך
};
