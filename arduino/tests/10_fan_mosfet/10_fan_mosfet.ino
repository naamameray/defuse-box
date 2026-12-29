/*
 * 10_fan_mosfet — מאוורר 12V דרך טרנזיסטור IRLZ44N (הזמנו)
 * --------------------------------------------------
 * ספרייה:  אין
 * חיבור (כשהספק וה-USB מנותקים!):
 *   ספק 12V (+)  -> חוט אדום של המאוורר
 *   חוט שחור     -> DRAIN  (הרגל האמצעית של ה-IRLZ44N)
 *   SOURCE       -> GND    (הרגל הימנית, כשהכיתוב מולכן)
 *   D6 -> 220Ω   -> GATE   (הרגל השמאלית)
 *   GATE -> 10kΩ -> GND
 *   דיודה 1N4007 במקביל למאוורר: הצד עם הפס ל-12V, הצד השני לחוט השחור
 *   GND של הספק  -> GND של הארדואינו   (חובה!)
 * !!!  12V לא נוגעים בשום פין של הארדואינו  !!!
 *
 * תוצאה:   המאוורר מאט בהדרגה, וה-Serial Monitor מראה את המהירות.
 * רשמו:    באיזה מספר הוא נעצר. שמים מספר קצת גבוה ממנו ב-FAN_PWM_MIN
 *          בקובץ capsule/config.h
 */
const int FAN_PIN = 6;

void setup() {
  Serial.begin(9600);
  pinMode(FAN_PIN, OUTPUT);
}

void loop() {
  for (int speed = 255; speed >= 0; speed -= 15) {
    analogWrite(FAN_PIN, speed);
    Serial.print("Speed = ");
    Serial.println(speed);
    delay(1500);
  }
  Serial.println("OFF");
  delay(2000);
}
