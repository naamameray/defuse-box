/*
 * 11_microphone — מיקרופון אלקטרט + מגבר LM358 (הזמנו)
 * --------------------------------------------------
 * ספרייה:  אין
 * חיבור:   יציאת המגבר (פין 1 של ה-LM358) -> A3
 *          המעגל המלא מתואר ב-README, בחלק "מעגלים".
 *
 * תוצאה:   פעמיים בשנייה מודפסים:
 *   center = הערך בשקט. צריך להיות בערך 512 (חצי מ-5V)
 *   peak   = הקפיצה הכי גדולה בחצי השנייה האחרונה
 * רשמו:    peak בשקט, peak בדיבור רגיל, ו-peak במחיאת כף.
 *          הסף CLAP_THRESHOLD ב-capsule/config.h צריך להיות
 *          באמצע, בין הדיבור למחיאה.
 */
const int MIC_PIN = A3;

void setup() {
  Serial.begin(9600);
}

void loop() {
  long sum = 0;
  long count = 0;
  int  low = 1023, high = 0;

  unsigned long start = millis();
  while (millis() - start < 500) {
    int value = analogRead(MIC_PIN);
    sum += value;
    count++;
    if (value < low)  low = value;
    if (value > high) high = value;
  }

  int center = sum / count;
  int peak   = max(high - center, center - low);
  Serial.print("center=");
  Serial.print(center);
  Serial.print("  peak=");
  Serial.println(peak);
}
