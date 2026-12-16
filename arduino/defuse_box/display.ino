/*
 * display.ino — כל מה שמוצג: מסך LCD, טיימר ומטריצת לדים
 * ------------------------------------------------------------
 * הפונקציות כאן רק מציירות. ההחלטות מה להציג נמצאות ב-defuse_box.ino
 */

// ======================= LCD =======================
// כותב שורה שלמה (16 תווים) כדי למחוק שאריות של טקסט קודם
void lcdLine(uint8_t row, const char* text) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", text);
  lcd.setCursor(0, row);
  lcd.print(buf);
}

void lcdShowIdle() {
  lcdLine(0, "   DEFUSE BOX");
  lcdLine(1, "  Press PLAY >");
}

// שורה 1: מספר סידורי ומודול נוכחי    "SN K7B-42   M1/6"
// שורה 2: שם המודול ופסילות           "LIGHT   Strk:X__"
void lcdShowStatus() {
  char line[17];
  snprintf(line, sizeof(line), "SN %s   M%u/%u",
           serialNumber, (unsigned)(currentModule + 1), (unsigned)NUM_MODULES);
  lcdLine(0, line);

  char s[4];
  for (uint8_t i = 0; i < MAX_STRIKES && i < 3; i++) s[i] = (i < strikes) ? 'X' : '_';
  s[3] = '\0';
  snprintf(line, sizeof(line), "%-7s Strk:%s", MODULE_NAMES[currentModule], s);
  lcdLine(1, line);
}

void lcdShowWin(unsigned long remaining) {
  char t[6];
  formatTime(remaining, t);
  char line[17];
  snprintf(line, sizeof(line), "Time left %s", t);
  lcdLine(0, " BOMB DEFUSED!");
  lcdLine(1, line);
}

void lcdShowBoom() {
  lcdLine(0, "  *** BOOM ***");
  lcdLine(1, "PLAY = new game");
}

// ======================= טיימר TM1637 =======================
// מציג mm:ss. זוכר מה הוצג כדי לא לשלוח שוב את אותו הדבר בכל loop
int  lastTimerValue = -1;
bool lastTimerColon = false;

void timerShowMs(unsigned long ms, bool colonOn) {
  unsigned long totalSec = (ms + 999) / 1000;
  int value = (totalSec / 60) * 100 + (totalSec % 60);
  if (value == lastTimerValue && colonOn == lastTimerColon) return;
  lastTimerValue = value;
  lastTimerColon = colonOn;
  timerDisplay.showNumberDecEx(value, colonOn ? 0b01000000 : 0, true);
}

void timerBlank() {
  if (lastTimerValue == -2) return;
  lastTimerValue = -2;
  timerDisplay.clear();
}

// ======================= מטריצה 8x8 =======================
// כל ציור הוא 8 בתים, בית לכל שורה. הביט השמאלי (0x80) = העמודה השמאלית.
int lastMatrixPattern = -1;   // איזה ציור מוצג עכשיו (כדי לא לצייר שוב)

void matrixDraw(const uint8_t rows[8], int patternId) {
  if (patternId == lastMatrixPattern) return;
  lastMatrixPattern = patternId;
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
  matrixDraw(empty, 0);
}

// שורות 0-5 = המודולים (שורה דולקת = מודול שנפתר), שורה 7 = הפסילות
void matrixShowProgress() {
  uint8_t rows[8] = { 0 };
  for (uint8_t m = 0; m < NUM_MODULES && m < 6; m++) {
    rows[m] = (m < currentModule) ? 0x7E : 0x00;
  }
  const uint8_t strikeRows[4] = { 0x00, 0xC0, 0xD8, 0xDB };
  rows[7] = strikeRows[strikes < 3 ? strikes : 3];
  matrixDraw(rows, 100 + currentModule * 10 + strikes);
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
  matrixDraw(check, 200);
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
  if (on) matrixDraw(x, 300);
  else    matrixDraw(empty, 301);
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
  matrixDraw(rows, 400 + ring);
}
