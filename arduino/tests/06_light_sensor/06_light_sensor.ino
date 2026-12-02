/*
 * 06_light_sensor — נגד תלוי אור (LDR)
 * --------------------------------------------------
 * חיבור (מחלק מתח):
 *   5V --[LDR]--+--> A2
 *               |
 *            [10kΩ]
 *               |
 *              GND
 * תוצאה:   בהתחלה נמדד "אור החדר" (baseline). אחר כך מודפס הערך כל 200ms,
 *          ו-"FLASHLIGHT!" כשהאור חזק בהרבה מאור החדר.
 * בדקו:    1. מה הערך באור רגיל   2. כשמכסים ביד   3. עם פנס הטלפון צמוד
 *          רשמו את שלושתם ב-notes/measurements.md
 */

const int LDR_PIN = A2;
const int FLASH_MARGIN = 300;   // כמה מעל אור החדר נחשב "פנס"
int baseline = 0;

void setup() {
  Serial.begin(9600);
  long sum = 0;
  for (int i = 0; i < 20; i++) {          // ממוצע של 20 מדידות = כיול
    sum += analogRead(LDR_PIN);
    delay(20);
  }
  baseline = sum / 20;
  Serial.print("Room light baseline = ");
  Serial.println(baseline);
}

void loop() {
  int value = analogRead(LDR_PIN);
  Serial.print("Light = ");
  Serial.print(value);
  if (value > baseline + FLASH_MARGIN) Serial.print("   FLASHLIGHT!");
  else if (value < baseline - 200)     Serial.print("   (covered)");
  Serial.println();
  delay(200);
}
