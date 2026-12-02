/*
 * 03_timer_tm1637 — תצוגת 4 ספרות כטיימר של הפצצה
 * --------------------------------------------------
 * ספרייה:  TM1637  (Avishay Orpaz)  -> #include <TM1637Display.h>
 * חיבור:   CLK->D4  DIO->D5  VCC->5V  GND->GND
 * תוצאה:   ספירה לאחור מ-05:00, הנקודתיים מהבהבות כל חצי שנייה.
 *          בסוף מוצג "----".
 * שימו לב: הקוד משתמש ב-millis() ולא ב-delay() לספירה, בדיוק כמו במשחק.
 */
#include <TM1637Display.h>

const int CLK_PIN = 4;
const int DIO_PIN = 5;
TM1637Display display(CLK_PIN, DIO_PIN);

const unsigned long GAME_TIME_MS = 5UL * 60UL * 1000UL;   // 5 דקות
unsigned long startTime;

void setup() {
  display.setBrightness(5);      // 0..7
  startTime = millis();
}

void loop() {
  unsigned long elapsed = millis() - startTime;

  if (elapsed >= GAME_TIME_MS) {
    const uint8_t dashes[] = { SEG_G, SEG_G, SEG_G, SEG_G };
    display.setSegments(dashes);
    return;
  }

  unsigned long remaining = (GAME_TIME_MS - elapsed) / 1000;   // שניות שנשארו
  int minutes = remaining / 60;
  int seconds = remaining % 60;
  bool colonOn = (elapsed / 500) % 2 == 0;                     // מהבהב כל חצי שנייה

  display.showNumberDecEx(minutes * 100 + seconds,
                          colonOn ? 0b01000000 : 0,            // הנקודתיים
                          true);                               // אפסים מובילים: 05:00
}
