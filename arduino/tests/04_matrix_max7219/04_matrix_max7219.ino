/*
 * 04_matrix_max7219 — מטריצת לדים 8x8 (בשביל המבוך)
 * --------------------------------------------------
 * ספרייה:  MD_MAX72XX  (majicDesigns)
 * חיבור:   VCC->5V  GND->GND  DIN->D11  CLK->D13  CS->D7
 *          (D11 ו-D13 ישמשו בהמשך גם את ה-RFID. זה בסדר, לכל אחד יש CS משלו)
 *
 * תוצאה, לפי הסדר (הודעה מתאימה מופיעה ב-Serial Monitor):
 *   1. השורה העליונה דולקת
 *   2. העמודה השמאלית דולקת
 *   3. נקודה בודדת בפינה השמאלית העליונה
 *   4. נקודה שרצה על כל המטריצה
 *
 * אם הכיוונים לא תואמים (למשל במקום שורה נדלקת עמודה, או שהכול הפוך):
 *   החליפו את HARDWARE_TYPE לאחת מהאפשרויות: GENERIC_HW / FC16_HW / PAROLA_HW / ICSTATION_HW
 *   ורשמו ב-notes/measurements.md איזו עבדה.
 *   (בהמשך נוכל גם פשוט "לסובב" את הקואורדינטות בקוד, אז זה לא קריטי.)
 */
#include <MD_MAX72xx.h>
#include <SPI.h>

#define HARDWARE_TYPE MD_MAX72XX::GENERIC_HW   // <-- לנסות אחרות אם צריך
#define MAX_DEVICES   1
#define CS_PIN        7

MD_MAX72XX mx = MD_MAX72XX(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);

// פונקציית עזר: מדליקה נקודה לפי (שורה, עמודה) כש-(0,0) = שמאל למעלה
void setDot(int row, int col, bool on) {
  mx.setPoint(row, 7 - col, on);
}

void setup() {
  Serial.begin(9600);
  mx.begin();
  mx.control(MD_MAX72XX::INTENSITY, 2);   // בהירות 0..15
  mx.clear();
}

void loop() {
  Serial.println("1. TOP row should be ON");
  mx.clear();
  for (int c = 0; c < 8; c++) setDot(0, c, true);
  delay(2000);

  Serial.println("2. LEFT column should be ON");
  mx.clear();
  for (int r = 0; r < 8; r++) setDot(r, 0, true);
  delay(2000);

  Serial.println("3. Single dot in TOP-LEFT corner");
  mx.clear();
  setDot(0, 0, true);
  delay(2000);

  Serial.println("4. Running dot");
  for (int r = 0; r < 8; r++) {
    for (int c = 0; c < 8; c++) {
      mx.clear();
      setDot(r, c, true);
      delay(60);
    }
  }
}
