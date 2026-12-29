/*
 * display.ino — כל מה שמוצג: מסך LCD, טיימר ומטריצת לדים
 * ------------------------------------------------------------
 * הפונקציות כאן רק מציירות. כל תצוגה זוכרת מה כבר מוצג ושולחת רק
 * את מה שהשתנה, כי כתיבה למסך איטית ועוצרת את שאר הקוד.
 */

// ======================= LCD =======================
char          lcdNow[2][17];          // מה מוצג עכשיו בכל שורה
uint8_t       shownFault   = FAULT_NONE;
unsigned long shownSinceMs = 0;

// כותב שורה (16 תווים), אבל שולח למסך רק תווים שהשתנו
void lcdLine(uint8_t row, const char* text) {
  char buf[17];
  snprintf_P(buf, sizeof(buf), PSTR("%-16s"), text);
  bool cursorReady = false;
  for (uint8_t i = 0; i < 16; i++) {
    if (buf[i] == lcdNow[row][i]) {
      cursorReady = false;
      continue;
    }
    if (!cursorReady) lcd.setCursor(i, row);
    lcd.write(buf[i]);
    lcdNow[row][i] = buf[i];
    cursorReady = true;
  }
}

void lcdLineF(uint8_t row, const __FlashStringHelper* text) {
  char buf[17];
  strncpy_P(buf, (const char*)text, 16);
  buf[16] = '\0';
  lcdLine(row, buf);
}

void lcdShowIdle() {
  lcdLineF(0, F("LANDING  CAPSULE"));
  lcdLineF(1, F("PLAY=go   0=demo"));
}

// שורה 1: חיים וחום            "HP  87% HEAT 20%"
// שורה 2: מה צריך לעשות עכשיו. כשיש שתי תקלות, מתחלפות כל 2 שניות
void lcdShowFlight() {
  char line[17];
  snprintf_P(line, sizeof(line), PSTR("HP%4u%% HEAT%3u%%"), (unsigned)hpPercent(), (unsigned)heat);
  lcdLine(0, line);

  if (activeCount() == 0) {
    shownFault = FAULT_NONE;
    lcdLineF(1, F("ALL SYSTEMS OK"));
    return;
  }
  bool current = shownFault != FAULT_NONE && faultActive(shownFault);
  if (!current || millis() - shownSinceMs >= 2000) {
    uint8_t f = (shownFault == FAULT_NONE) ? 0 : shownFault;
    do { f = (f + 1) % NUM_FAULTS; } while (!faultActive(f));
    lcdFocus(f);
  }
  faultText(shownFault, line);
  lcdLine(1, line);
}

// מציג מיד תקלה מסוימת (למשל כשהיא מתחילה, או כשמקלידים לה קוד)
void lcdFocus(uint8_t f) {
  shownFault   = f;
  shownSinceMs = millis();
}

void lcdShowLanded() {
  lcdLineF(0, F("LANDED SAFELY!"));
  if (HAS_RFID) lcdLineF(1, F("Commander card?"));
  else          lcdLineF(1, F("Press 9 = card"));
}

void lcdShowWin() {
  char line[17];
  snprintf_P(line, sizeof(line), PSTR("HP left: %u%%"), (unsigned)hpPercent());
  lcdLineF(0, F(" HATCH IS OPEN!"));
  lcdLine(1, line);
}

void lcdShowCrash() {
  lcdLineF(0, F("*** CRASHED! ***"));
  lcdLineF(1, F("PLAY = new game"));
}

// ======================= טיימר TM1637 =======================
// מציג mm:ss
int  lastTimerValue = -1;
bool lastTimerColon = false;

void timerShowMs(unsigned long ms, bool colonOn) {
  unsigned long totalSec = (ms + 999) / 1000;   // עיגול למעלה: 05:00 ולא 04:59 בהתחלה
  int value = (totalSec / 60) * 100 + (totalSec % 60);
  if (value == lastTimerValue && colonOn == lastTimerColon) return;
  lastTimerValue = value;
  lastTimerColon = colonOn;
  timerDisplay.showNumberDecEx(value, colonOn ? 0b01000000 : 0, true);
}

// ======================= מטריצה 8x8 =======================
// כל ציור הוא 8 בתים, בית לכל שורה. הביט השמאלי (0x80) = העמודה השמאלית.
uint8_t matrixNow[8];   // מה מצויר עכשיו

void matrixDraw(const uint8_t rows[8]) {
  if (memcmp(rows, matrixNow, 8) == 0) return;
  memcpy(matrixNow, rows, 8);
  matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (uint8_t r = 0; r < 8; r++) {
    for (uint8_t c = 0; c < 8; c++) {
      matrix.setPoint(r, 7 - c, rows[r] & (0x80 >> c));
    }
  }
  matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}

void matrixClear() {
  const uint8_t empty[8] = { 0 };
  matrixDraw(empty);
}

// מד חיים: 64 לדים = 100%, מתמלא מלמטה
void matrixShowHp() {
  uint8_t lit = ((unsigned)hpPercent() * 64 + 99) / 100;
  uint8_t rows[8] = { 0 };
  for (uint8_t r = 0; r < 8 && lit > 0; r++) {
    uint8_t n = lit > 8 ? 8 : lit;
    rows[7 - r] = 0xFF << (8 - n);
    lit -= n;
  }
  matrixDraw(rows);
}

// הנקודה הבורחת, ו-4 סימנים מסביב לריבוע המטרה באמצע
void matrixShowDrift(uint8_t row, uint8_t col) {
  uint8_t rows[8] = { 0, 0, 0b00100100, 0, 0, 0b00100100, 0, 0 };
  rows[row] |= 0x80 >> col;
  matrixDraw(rows);
}

void matrixShowCheck() {
  const uint8_t check[8] = {
    0b00000000,
    0b00000001,
    0b00000010,
    0b00000100,
    0b10001000,
    0b01010000,
    0b00100000,
    0b00000000
  };
  matrixDraw(check);
}

void matrixShowX(bool on) {
  const uint8_t x[8] = {
    0b10000001,
    0b01000010,
    0b00100100,
    0b00011000,
    0b00011000,
    0b00100100,
    0b01000010,
    0b10000001
  };
  const uint8_t empty[8] = { 0 };
  if (on) matrixDraw(x);
  else    matrixDraw(empty);
}

// טבעת מרובעת סביב המרכז. ring = 0 (קטנה) עד 3 (שפת המטריצה)
void matrixExplosionFrame(uint8_t ring) {
  if (ring > 3) ring = 3;
  uint8_t rows[8] = { 0 };
  uint8_t lo = 3 - ring, hi = 4 + ring;
  for (uint8_t r = lo; r <= hi; r++) {
    for (uint8_t c = lo; c <= hi; c++) {
      if (r == lo || r == hi || c == lo || c == hi) rows[r] |= (0x80 >> c);
    }
  }
  matrixDraw(rows);
}
