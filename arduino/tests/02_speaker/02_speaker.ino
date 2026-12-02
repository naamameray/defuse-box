/*
 * 02_speaker — רמקול דרך טרנזיסטור 2N2222 (דרישת הטרנזיסטור!)
 * --------------------------------------------------
 * חיבור:
 *   D3 --[1kΩ]--> בסיס (B, הרגל האמצעית)
 *   פולט  (E) --> GND
 *   קולט  (C) --> רגל אחת של הרמקול
 *   רגל שנייה של הרמקול --[33Ω]--> 5V
 *
 * זיהוי רגליים: מחזיקים את הטרנזיסטור כשהצד השטוח עם הכיתוב מולכן
 * והרגליים למטה. הבסיס תמיד באמצע.
 *   כתוב 2N2222 / PN2222   -> משמאל לימין: E  B  C
 *   כתוב P2N2222           -> משמאל לימין: C  B  E
 *   הצליל חלש מאוד? כנראה E ו-C הפוכים: הופכים את הטרנזיסטור (הבסיס נשאר באמצע).
 *
 * תוצאה: כל 3 שניות רצף צלילים: תקתוק x3, "דינג" (הצלחה), "באזז" (פסילה), "בום".
 */

const int SPEAKER_PIN = 3;

void tick()      { tone(SPEAKER_PIN, 2000, 30); delay(1000); }
void ding()      { tone(SPEAKER_PIN, 880, 120); delay(130); tone(SPEAKER_PIN, 1320, 200); delay(400); }
void strike()    { tone(SPEAKER_PIN, 150, 400); delay(600); }

void boom() {
  for (int f = 1200; f > 100; f -= 20) {   // צליל יורד = פיצוץ
    tone(SPEAKER_PIN, f, 10);
    delay(10);
  }
  noTone(SPEAKER_PIN);
  delay(500);
}

void setup() {
  Serial.begin(9600);
  Serial.println("Speaker test");
}

void loop() {
  Serial.println("tick x3");  tick(); tick(); tick();
  Serial.println("ding");     ding();
  Serial.println("strike");   strike();
  Serial.println("boom");     boom();
  delay(3000);
}
