/*
 * 11_microphone — מיקרופון אלקטרט ישר לארדואינו, בלי מגבר (הזמנו)
 * --------------------------------------------------
 * ספרייה:  אין
 * חיבור (כשה-USB מנותק):
 *   3.3V -> נגד 2.2kΩ -> המיקרופון (+)
 *   המיקרופון (+)     -> A3
 *   המיקרופון (-)     -> GND    (הרגל שמחוברת לגוף המתכת)
 *   לא 5V: ה-5V רועש בגלל המסכים, וה-3.3V נקי יותר.
 *
 * תוצאה:   פעמיים בשנייה מודפסים:
 *   now  = הערך עכשיו. אצלנו בערך 580
 *   peak = הקפיצה הכי גדולה בחצי השנייה האחרונה, נמדדת כמו במשחק
 * רשמו:    peak בשקט, ו-peak במחיאת כף קרובה (בערך 10 ס"מ).
 *          הסף CLAP_THRESHOLD ב-pet/config.h צריך להיות באמצע.
 */
const int MIC_PIN = A3;

void setup() {
  Serial.begin(9600);
}

void loop() {
  int peak = 0;
  int now  = 0;

  unsigned long start = millis();
  while (millis() - start < 500) {
    int low = 1023, high = 0;
    for (int i = 0; i < 24; i++) {
      int value = analogRead(MIC_PIN);
      if (value < low)  low  = value;
      if (value > high) high = value;
    }
    peak = max(peak, high - low);
    now  = high;
  }

  Serial.print("peak=");
  Serial.print(peak);
  Serial.print("  now=");
  Serial.println(now);
}
