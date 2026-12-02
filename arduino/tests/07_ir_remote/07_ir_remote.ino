/*
 * 07_ir_remote — קריאת הקודים של כפתורי השלט
 * --------------------------------------------------
 * ספרייה:  IRremote  (גרסה 4 ומעלה, של shirriff / ArminJo)
 * חיבור:   מקלט IR:  OUT/S -> D2   VCC/+ -> 5V   GND/- -> GND
 *          (על הלוח הקטן כתוב בדרך כלל S, +, -)
 * תוצאה:   בכל לחיצה מודפס הקוד של הכפתור, למשל: Command: 0x45
 * חשוב:    לחצו על כל כפתור בשלט אחד-אחד ורשמו את הטבלה המלאה
 *          ב-notes/measurements.md. נשתמש בה במשחק.
 */
#include <IRremote.hpp>

const int IR_PIN = 2;

void setup() {
  Serial.begin(9600);
  IrReceiver.begin(IR_PIN, ENABLE_LED_FEEDBACK);
  Serial.println("Press buttons on the remote...");
}

void loop() {
  if (IrReceiver.decode()) {
    // מתעלמים מ"חזרות" כשמחזיקים כפתור לחוץ
    if (!(IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT)) {
      Serial.print("Command: 0x");
      Serial.println(IrReceiver.decodedIRData.command, HEX);
    }
    IrReceiver.resume();   // מוכן ללחיצה הבאה
  }
}
