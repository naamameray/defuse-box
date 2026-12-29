/*
 * sensors.ino — קריאת החיישנים
 * ------------------------------------------------------------
 * הפונקציות כאן רק מודדות ועונות. מה עושים עם התשובה נמצא ב-needs.ino
 */

int           roomLight     = 512;   // אור החדר, נמדד בתחילת כל משחק
int           micCenter     = 512;   // הערך של המיקרופון בשקט
unsigned long lastClapAt    = 0;
unsigned long lastCardCheck = 0;

#if HAS_RFID
MFRC522 rfid(PIN_RFID_SS, PIN_RFID_RST);
#endif

void sensorsBegin() {
#if HAS_RFID
  SPI.begin();
  rfid.PCD_Init();
#endif
}

// ======================= חיישן אור =======================
void calibrateLight() {
  long sum = 0;
  for (uint8_t i = 0; i < 16; i++) sum += analogRead(PIN_LIGHT);
  roomLight = sum / 16;
  if (HAS_LIGHT) {
    Serial.print(F("# room light "));
    Serial.println(roomLight);
  }
}

// באחוזים ולא במספר קבוע, כדי שיעבוד גם בחדר חשוך וגם בכיתה מוארת
bool isDark() {
  return analogRead(PIN_LIGHT) < (long)roomLight * LIGHT_DARK_PCT / 100;
}

// ======================= מיקרופון =======================
void micReset() {
  long sum = 0;
  for (uint8_t i = 0; i < 32; i++) sum += analogRead(PIN_MIC);
  micCenter  = sum / 32;
  lastClapAt = millis();
}

// מחזיר true פעם אחת לכל מחיאה
bool clapHeard() {
  bool loud = false;
  for (uint8_t i = 0; i < 8; i++) {                  // כמה דגימות, כי מחיאה קצרה מאוד
    if (abs(analogRead(PIN_MIC) - micCenter) > CLAP_THRESHOLD) loud = true;
  }
  if (!loud || soundJustPlayed()) return false;      // מתעלמים מהרמקול שלנו
  if (millis() - lastClapAt < CLAP_GAP_MS) return false;
  lastClapAt = millis();
  return true;
}

// ======================= ג'ויסטיק =======================
// מחזיר כמה להזיז את הנקודה: שלילי = שמאלה/למעלה, חיובי = ימינה/למטה
int joystickAxis(bool vertical) {
  bool useY  = JOY_SWAP_XY ? !vertical : vertical;
  int  value = analogRead(useY ? PIN_JOY_Y : PIN_JOY_X) - 512;
  if (vertical ? JOY_INVERT_Y : JOY_INVERT_X) value = -value;
  if (abs(value) < JOY_DEADZONE) return 0;
  return (long)value * JOY_SPEED / 512;
}

// ======================= כרטיס האוכל =======================
// מחזיר true כשהכרטיס הנכון מוצמד לקורא
bool cardPresented() {
#if HAS_RFID
  // כל בדיקה עוצרת את הקוד ל-25ms, אז לא בודקים בזמן ספירת מחיאות
  if (HAS_MIC && needActive(NEED_MUSIC)) return false;
  if (millis() - lastCardCheck < RFID_POLL_MS) return false;
  lastCardCheck = millis();
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return false;

  Serial.print(F("# card UID"));
  for (uint8_t i = 0; i < rfid.uid.size; i++) {
    Serial.print(F(" 0x"));
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();
  bool ok = ACCEPT_ANY_CARD || memcmp(rfid.uid.uidByte, FOOD_UID, 4) == 0;
  rfid.PICC_HaltA();
  return ok;
#else
  return false;
#endif
}
