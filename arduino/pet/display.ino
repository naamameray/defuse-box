/*
 * display.ino — כל מה שמוצג: מסך LCD, טיימר ופרצופים על המטריצה
 * ------------------------------------------------------------
 * הפונקציות כאן רק מציירות. כל תצוגה זוכרת מה כבר מוצג ושולחת רק
 * את מה שהשתנה, כי כתיבה למסך איטית ועוצרת את שאר הקוד.
 */

// ======================= LCD =======================
char          lcdNow[2][17];          // מה מוצג עכשיו בכל שורה
uint8_t       shownNeed    = NEED_NONE;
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

// שורה 1: שלב ומצב רוח         "BABY   MOOD  87%"
// שורה 2: מה היא צריכה עכשיו. כשיש שני צרכים, הם מתחלפים כל 2 שניות
void lcdShowAlive() {
  char line[17];
  snprintf_P(line, sizeof(line), PSTR("%s   MOOD %3u%%"), isKid() ? "KID " : "BABY", (unsigned)moodPercent());
  lcdLine(0, line);

  if (activeCount() == 0) {
    shownNeed = NEED_NONE;
    if (mood >= 7000)      lcdLineF(1, F("I AM HAPPY!"));
    else if (mood >= 4000) lcdLineF(1, F("I AM OK"));
    else                   lcdLineF(1, F("I AM SAD..."));
    return;
  }
  bool current = shownNeed != NEED_NONE && needActive(shownNeed);
  if (!current || millis() - shownSinceMs >= 2000) {
    uint8_t n = (shownNeed == NEED_NONE) ? 0 : shownNeed;
    do { n = (n + 1) % NUM_NEEDS; } while (!needActive(n));
    lcdFocus(n);
  }
  needText(shownNeed, line);
  lcdLine(1, line);
}

// מציג מיד צורך מסוים (למשל כשהוא מתחיל, או כשמקלידים לו קוד)
void lcdFocus(uint8_t n) {
  shownNeed    = n;
  shownSinceMs = millis();
}

// ======================= טיימר TM1637 =======================
// מציג את הגיל של החיה, mm:ss
int  lastTimerValue = -1;
bool lastTimerColon = false;

void timerShowAge(unsigned long ms, bool colonOn) {
  unsigned long totalSec = ms / 1000;
  int value = (totalSec / 60) * 100 + (totalSec % 60);
  if (value == lastTimerValue && colonOn == lastTimerColon) return;
  lastTimerValue = value;
  lastTimerColon = colonOn;
  timerDisplay.showNumberDecEx(value, colonOn ? 0b01000000 : 0, true);
}

// ======================= מטריצה 8x8 =======================
// כל ציור הוא 8 בתים, בית לכל שורה. הביט השמאלי (0x80) = העמודה השמאלית.
uint8_t       matrixNow[8];           // מה מצויר עכשיו
unsigned long matrixRefreshMs = 0;

void matrixDraw(const uint8_t rows[8]) {
  // פעם בשנייה שולחים הכול מחדש, גם את ההגדרות. הפרעה חשמלית (מאוורר, סרוו)
  // יכולה לשבש את השבב של המטריצה, ובלי זה היא הייתה נשארת חשוכה או חלקית
  bool refresh = millis() - matrixRefreshMs >= 1000;
  if (!refresh && memcmp(rows, matrixNow, 8) == 0) return;
  if (refresh) {
    matrixRefreshMs = millis();
    matrix.control(MD_MAX72XX::TEST, MD_MAX72XX::OFF);
    matrix.control(MD_MAX72XX::DECODE, MD_MAX72XX::OFF);
    matrix.control(MD_MAX72XX::SCANLIMIT, 7);          // כל 8 השורות
    matrix.control(MD_MAX72XX::INTENSITY, MATRIX_INTENSITY);
    matrix.control(MD_MAX72XX::SHUTDOWN, MD_MAX72XX::OFF);
  }
  memcpy(matrixNow, rows, 8);
  matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (uint8_t r = 0; r < 8; r++) {
    for (uint8_t c = 0; c < 8; c++) {
      matrix.setPoint(r, 7 - c, rows[r] & (0x80 >> c));
    }
  }
  matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}

// ======================= פרצופים =======================
// כל שורה כאן היא שורה במטריצה: 1 = לד דולק. אפשר לצייר מחדש!
// הסדר חייב להתאים ל-FaceId ב-config.h
const uint8_t FACES[][8] PROGMEM = {
  { // FACE_EGG
    0b00011000,
    0b00111100,
    0b01111110,
    0b01111110,
    0b11111111,
    0b11111111,
    0b01111110,
    0b00111100,
  },
  { // FACE_CRACK
    0b00011000,
    0b00111100,
    0b01111110,
    0b01011010,
    0b10100101,
    0b11111111,
    0b01111110,
    0b00111100,
  },
  { // FACE_HAPPY
    0b00000000,
    0b01100110,
    0b01100110,
    0b00000000,
    0b10000001,
    0b01000010,
    0b00111100,
    0b00000000,
  },
  { // FACE_OK
    0b00000000,
    0b01100110,
    0b01100110,
    0b00000000,
    0b00000000,
    0b01111110,
    0b00000000,
    0b00000000,
  },
  { // FACE_SAD
    0b00000000,
    0b01100110,
    0b01100110,
    0b00000000,
    0b00111100,
    0b01000010,
    0b10000001,
    0b00000000,
  },
  { // FACE_HUNGRY
    0b01100110,
    0b01100110,
    0b00000000,
    0b00111100,
    0b01000010,
    0b01000010,
    0b00111100,
    0b00000000,
  },
  { // FACE_EATING
    0b00000000,
    0b01100110,
    0b01100110,
    0b00000000,
    0b01111110,
    0b01111110,
    0b00000000,
    0b00000000,
  },
  { // FACE_HOT
    0b01000010,
    0b10100101,
    0b00000000,
    0b01111110,
    0b00011000,
    0b00011000,
    0b00011000,
    0b00000000,
  },
  { // FACE_SLEEPY
    0b00000000,
    0b00000000,
    0b11100111,
    0b00000000,
    0b00000000,
    0b00011000,
    0b00011000,
    0b00000000,
  },
  { // FACE_MUSIC
    0b00001111,
    0b00001001,
    0b00001001,
    0b00001001,
    0b00111011,
    0b01111011,
    0b00110000,
    0b00000000,
  },
  { // FACE_BORED
    0b00000000,
    0b00110011,
    0b00110011,
    0b00000000,
    0b00000000,
    0b00000000,
    0b01111100,
    0b00000000,
  },
  { // FACE_SICK
    0b10100101,
    0b01000010,
    0b10100101,
    0b00000000,
    0b00000000,
    0b01100110,
    0b10011001,
    0b00000000,
  },
  { // FACE_HEART
    0b00000000,
    0b01100110,
    0b11111111,
    0b11111111,
    0b11111111,
    0b01111110,
    0b00111100,
    0b00011000,
  },
  { // FACE_DANCE_L
    0b11001100,
    0b11001100,
    0b00000000,
    0b10000100,
    0b01111000,
    0b00000000,
    0b00110000,
    0b01001000,
  },
  { // FACE_DANCE_R
    0b00110011,
    0b00110011,
    0b00000000,
    0b00100001,
    0b00011110,
    0b00000000,
    0b00001100,
    0b00010010,
  },
  { // FACE_EMPTY
    0b00000000,
    0b00000000,
    0b00000000,
    0b00000000,
    0b00000000,
    0b00000000,
    0b00000000,
    0b00000000,
  },
};

void showFace(uint8_t face) {
  uint8_t rows[8];
  memcpy_P(rows, FACES[face], 8);
  matrixDraw(rows);
}

unsigned long reactionStartMs = 0;
bool          reacting        = false;
bool          reactionIsDance = false;

// אחרי טיפול: לב, או ריקוד
void showReaction(bool dance) {
  reacting        = true;
  reactionIsDance = dance;
  reactionStartMs = millis();
}

// בוחר איזה פרצוף להציג עכשיו
void showAliveFace() {
  unsigned long now = millis();
  unsigned long age = now - stateStartMs;

  if (age < 2000) {                        // בוקעת מהביצה
    reacting = false;
    showFace(age < 700 ? FACE_EGG : FACE_CRACK);
    return;
  }
  if (reacting) {
    unsigned long t = now - reactionStartMs;
    if (t >= REACTION_MS)       reacting = false;
    else if (reactionIsDance) { showFace((t / 250) % 2 ? FACE_DANCE_L : FACE_DANCE_R); return; }
    else                      { showFace(FACE_HEART); return; }
  }
  if (doorOpen) {                          // לועסת
    showFace((now / 200) % 2 ? FACE_EATING : FACE_HUNGRY);
    return;
  }

  if (now % 3000 < 150) {                  // מצמוץ
    uint8_t rows[8];
    memcpy_P(rows, FACES[mood >= 7000 ? FACE_HAPPY : mood >= 4000 ? FACE_OK : FACE_SAD], 8);
    rows[1] = 0;                           // רק חצי מהעיניים
    if (activeCount() == 0) { matrixDraw(rows); return; }
  }

  switch (activeCount() == 0 ? (uint8_t)NEED_NONE : shownNeed) {
    case NEED_FOOD:     showFace(FACE_HUNGRY); break;
    case NEED_COOL:     showFace(FACE_HOT);    break;
    case NEED_SLEEP:    showFace(FACE_SLEEPY); break;
    case NEED_MUSIC:    showFace(FACE_MUSIC);  break;
    case NEED_PLAY:     showFace(FACE_BORED);  break;
    case NEED_MEDICINE: showFace(FACE_SICK);   break;
    case NEED_LOVE:     showFace(FACE_SAD);    break;
    default:
      showFace(mood >= 7000 ? FACE_HAPPY : mood >= 4000 ? FACE_OK : FACE_SAD);
  }
}

// משחק החטיפים: הנקודה שלנו קבועה, והחטיף מהבהב
void matrixShowTreat(uint8_t row, uint8_t col, uint8_t tRow, uint8_t tCol) {
  uint8_t rows[8] = { 0 };
  rows[row] |= 0x80 >> col;
  if ((millis() / 150) % 2) rows[tRow] |= 0x80 >> tCol;
  matrixDraw(rows);
}
