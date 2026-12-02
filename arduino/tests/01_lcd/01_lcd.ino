/*
 * 01_lcd — בדיקת מסך LCD 1602 עם I2C
 * --------------------------------------------------
 * ספרייה:  LiquidCrystal I2C  (Frank de Brabander)
 * חיבור:   GND->GND  VCC->5V  SDA->A4  SCL->A5
 * תוצאה:   שורה 1: DEFUSE BOX   שורה 2: מונה שניות שעולה
 * בעיה?    המסך דולק אבל ריק -> סובבו את הבורג הכחול מאחור (ניגודיות)
 *          לא עובד בכלל -> החליפו 0x27 ב-0x3F (לפי 00_i2c_scanner)
 * שימו לב: המסך לא תומך בעברית, רק אנגלית ומספרים.
 */
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const byte LCD_ADDRESS = 0x27;   // <-- לשנות אם הסורק מצא כתובת אחרת
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);

void setup() {
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("DEFUSE BOX");
  lcd.setCursor(0, 1);
  lcd.print("LCD OK!");
  delay(1500);
}

void loop() {
  lcd.setCursor(0, 1);
  lcd.print("Seconds: ");
  lcd.print(millis() / 1000);
  lcd.print("   ");   // מוחק שאריות של מספרים ארוכים יותר
  delay(250);
}
