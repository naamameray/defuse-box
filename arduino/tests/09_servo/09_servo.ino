/*
 * 09_servo — מנוע הסרוו (המנעול של המכסה)
 * --------------------------------------------------
 * ספרייה:  Servo (מובנית)
 * חיבור (צבעי החוטים של SG90):
 *   חום   -> GND
 *   אדום  -> 5V
 *   כתום  -> D8   (אות)
 * תוצאה:   הסרוו עובר כל 2 שניות בין 0° (נעול) ל-90° (פתוח).
 * שימו לב: אם הארדואינו מתאפס כשהסרוו זז - זה מחוסר זרם. לבדיקה זה בסדר,
 *          במשחק הסופי הסרוו יקבל חשמל מהממיר LM2596.
 */
#include <Servo.h>

const int SERVO_PIN    = 8;
const int LOCKED_ANGLE = 0;
const int OPEN_ANGLE   = 90;
Servo lockServo;

void setup() {
  Serial.begin(9600);
  lockServo.attach(SERVO_PIN);
}

void loop() {
  Serial.println("LOCKED (0)");
  lockServo.write(LOCKED_ANGLE);
  delay(2000);

  Serial.println("OPEN (90)");
  lockServo.write(OPEN_ANGLE);
  delay(2000);
}
