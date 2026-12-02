/*
 * 05_joystick — בדיקת ג'ויסטיק
 * --------------------------------------------------
 * חיבור:   GND->GND  +5V->5V  VRx->A0  VRy->A1   (SW לא בשימוש)
 * תוצאה:   ב-Serial Monitor: ערכי X ו-Y (0..1023) והכיוון.
 *          במנוחה בערך 512 / 512.
 * רשמו:    לאיזה כיוון פיזי כל הודעה מתאימה. אם "UP" מופיע כשמזיזים למטה,
 *          נהפוך את זה בקוד המשחק.
 */

const int JOY_X = A0;
const int JOY_Y = A1;
const int LOW_T  = 300;   // סף תחתון
const int HIGH_T = 700;   // סף עליון

void setup() {
  Serial.begin(9600);
}

void loop() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);

  String dir = "CENTER";
  if      (x < LOW_T)  dir = "LEFT";
  else if (x > HIGH_T) dir = "RIGHT";
  else if (y < LOW_T)  dir = "UP";
  else if (y > HIGH_T) dir = "DOWN";

  Serial.print("X=");  Serial.print(x);
  Serial.print("  Y="); Serial.print(y);
  Serial.print("  -> "); Serial.println(dir);
  delay(200);
}
