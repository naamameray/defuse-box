/*
 * 08_rfid — קריאת המספר הייחודי (UID) של הכרטיס ומחזיק המפתחות
 * --------------------------------------------------
 * ספרייה:  MFRC522  (GithubCommunity)
 *
 * !!!  ה-RC522 עובד על 3.3V בלבד. חיבור ל-5V שורף אותו  !!!
 *
 * חיבור:
 *   3.3V -> 3.3V      RST  -> D9
 *   GND  -> GND       SDA  -> D10   (זה ה-SS)
 *   SCK  -> D13       MOSI -> D11
 *   MISO -> D12       IRQ  -> לא מחובר
 *
 * תוצאה:   בהתחלה מודפסת גרסת הקורא (אם כתוב 0x00 או 0xFF - בעיית חיבור).
 *          כשמקרבים כרטיס: UID: 0xA1, 0xB2, 0xC3, 0xD4
 * רשמו:    את ה-UID של הכרטיס ושל מחזיק המפתחות (משתי הערכות = 4 פריטים)
 */
#include <SPI.h>
#include <MFRC522.h>

const int SS_PIN  = 10;
const int RST_PIN = 9;
MFRC522 rfid(SS_PIN, RST_PIN);

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  delay(50);
  rfid.PCD_DumpVersionToSerial();
  Serial.println("Bring a card close to the reader...");
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial())   return;

  Serial.print("UID: ");
  for (byte i = 0; i < rfid.uid.size; i++) {
    Serial.print("0x");
    if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
    Serial.print(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1) Serial.print(", ");
  }
  Serial.println();

  rfid.PICC_HaltA();   // מונע קריאה כפולה של אותו כרטיס
  delay(500);
}
