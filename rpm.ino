#include <Arduino_GFX_Library.h>
#include <math.h>

// Definicije boja (RGB565)
#define BLACK     0x0000
#define WHITE     0xFFFF
#define RED       0xF800
#define GREEN     0x07E0
#define YELLOW    0xFFE0
#define ORANGE    0xFD20
#define DARKGREY  0x39E7
#define LIGHTGREY 0xC618

// Pinovi za ekran (ESP32-8048S070) i potenciometar
#define GFX_BL    2
#define POT_PIN   18   // GPIO 18 na P5 konektoru

Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    41 /* DE */, 40 /* VSYNC */, 39 /* HSYNC */, 42 /* PCLK */,
    14 /* R0 */, 21 /* R1 */, 47 /* R2 */, 48 /* R3 */, 45 /* R4 */,
    9  /* G0 */, 46 /* G1 */, 3  /* G2 */, 8  /* G3 */, 16 /* G4 */, 1 /* G5 */,
    15 /* B0 */, 7  /* B1 */, 6  /* B2 */, 5  /* B3 */, 4  /* B4 */,
    0 /* hsync_polarity */, 210 /* hsync_front_porch */, 30 /* hsync_pulse_width */, 16 /* hsync_back_porch */,
    0 /* vsync_polarity */, 22  /* vsync_front_porch */, 13 /* vsync_pulse_width */, 10 /* vsync_back_porch */,
    0 /* pclk_active_neg */, 10000000 /* prefer_speed */
);

Arduino_RGB_Display *gfx = new Arduino_RGB_Display(
    800 /* width */, 480 /* height */, rgbpanel, 0 /* rotation */, true /* auto_flush */
);

// Geometrija obrtomera na sredini ekrana (800x480)
const int CX = 400;         // Centar X
const int CY = 250;         // Centar Y
const int RADIUS = 210;     // Poluprečnik brojčanika
const int MAX_RPM = 8000;   // Maksimalni obrtaji (8 x 1000)

// Uglovi skale (od 135° dole levo do 405° dole desno = luk od 270°)
const float START_ANGLE = 135.0;
const float END_ANGLE   = 405.0;

// Pamćenje prethodnih vrednosti radi brzog osvežavanja bez treperenja
float prevAngle = -999;
int prevRpm = -1;
bool prevShiftState = false;
float smoothedAdc = 0;

// Posebna funkcija za ispis brojeva 0 - 8 (da se nikada ne obrišu)
void drawNumbers() {
  for (int i = 0; i <= 8; i++) {
    float rpmVal = i * 1000.0;
    float angleDeg = START_ANGLE + (rpmVal / MAX_RPM) * (END_ANGLE - START_ANGLE);
    float angleRad = angleDeg * PI / 180.0;

    uint16_t numColor = (rpmVal >= 6000) ? RED : WHITE;

    int textR = RADIUS - 48;
    int tx = CX + cos(angleRad) * textR - 10;
    int ty = CY + sin(angleRad) * textR - 12;

    gfx->setTextColor(numColor);
    gfx->setTextSize(3);
    gfx->setCursor(tx, ty);
    gfx->print(i);
  }
}

// Crtanje statične pozadine obrtomera (izvršava se samo jednom u setup-u)
void drawDialBackground() {
  gfx->fillScreen(BLACK);

  // Spoljašnji prstenovi
  gfx->drawCircle(CX, CY, RADIUS, LIGHTGREY);
  gfx->drawCircle(CX, CY, RADIUS - 1, LIGHTGREY);
  gfx->drawCircle(CX, CY, RADIUS - 2, DARKGREY);

  // Podeoci na svakih 250 RPM (ukupno 32 podeoka za 0 - 8000 RPM)
  for (int i = 0; i <= 32; i++) {
    float rpmVal = i * 250.0;
    float angleDeg = START_ANGLE + (rpmVal / MAX_RPM) * (END_ANGLE - START_ANGLE);
    float angleRad = angleDeg * PI / 180.0;

    bool isMajor = (i % 4 == 0);
    int innerR = isMajor ? (RADIUS - 26) : (RADIUS - 15);
    int outerR = RADIUS - 5;

    // Crvena zona od 6500 RPM naviše
    uint16_t tickColor = (rpmVal >= 6500) ? RED : WHITE;

    int x1 = CX + cos(angleRad) * innerR;
    int y1 = CY + sin(angleRad) * innerR;
    int x2 = CX + cos(angleRad) * outerR;
    int y2 = CY + sin(angleRad) * outerR;

    gfx->drawLine(x1, y1, x2, y2, tickColor);
    if (isMajor) {
      gfx->drawLine(x1 + 1, y1, x2 + 1, y2, tickColor);
      gfx->drawLine(x1, y1 + 1, x2, y2 + 1, tickColor);
    }
  }

  // Ispis brojeva 0 - 8
  drawNumbers();

  // Oznaka na vrhu brojčanika
  gfx->setTextColor(LIGHTGREY);
  gfx->setTextSize(2);
  gfx->setCursor(CX - 54, CY - 85);
  gfx->print("RPM x1000");

  // Okvir za digitalni prikaz obrtaja pri dnu
  gfx->drawRoundRect(CX - 95, CY + 115, 190, 55, 8, DARKGREY);
}

// Crtanje ili brisanje skraćene kazaljke (ne dodiruje brojeve)
void drawNeedle(float angleDeg, uint16_t color) {
  float rad = angleDeg * PI / 180.0;
  float perpRad = (angleDeg + 90.0) * PI / 180.0;

  int tipLen = RADIUS - 70; // Skraćeno da vrh ide tik do brojeva
  int tailLen = 25;
  int baseHalfW = 6;

  int tipX = CX + cos(rad) * tipLen;
  int tipY = CY + sin(rad) * tipLen;

  int tailX = CX - cos(rad) * tailLen;
  int tailY = CY - sin(rad) * tailLen;

  int leftX  = tailX + cos(perpRad) * baseHalfW;
  int leftY  = tailY + sin(perpRad) * baseHalfW;
  int rightX = tailX - cos(perpRad) * baseHalfW;
  int rightY = tailY - sin(perpRad) * baseHalfW;

  gfx->fillTriangle(tipX, tipY, leftX, leftY, rightX, rightY, color);
}

void setup() {
  Serial.begin(115200);

  // Podešavanje ADC-a za potenciometar na GPIO 18
  analogReadResolution(12);       // 0 - 4095
  analogSetAttenuation(ADC_11db); // Pun opseg 0 - 3.3V

  pinMode(GFX_BL, OUTPUT);
  digitalWrite(GFX_BL, HIGH);

  gfx->begin();
  drawDialBackground();
}

void loop() {
  // Očitavanje potenciometra sa blagim filtriranjem da kazaljka ne podrhtava
  int rawAdc = analogRead(POT_PIN);
  smoothedAdc = (smoothedAdc * 0.80) + (rawAdc * 0.20);

  // Pretvaranje vrednosti potenciometra (0 - 4095) u obrtaje (0 - 8000 RPM)
  int rpm = map((int)smoothedAdc, 0, 4095, 0, MAX_RPM);
  rpm = constrain(rpm, 0, MAX_RPM);

  // Izračunavanje ugla kazaljke
  float currentAngle = START_ANGLE + ((float)rpm / MAX_RPM) * (END_ANGLE - START_ANGLE);

  // Ažuriraj kazaljku samo ako se ugao promenio za bar 0.3 stepena
  if (abs(currentAngle - prevAngle) >= 0.3) {
    if (prevAngle > -900) {
      drawNeedle(prevAngle, BLACK); // Obriši staru kazaljku crnom bojom
    }

    // Osveži oznaku "RPM x1000" ako je kazaljka prešla preko nje
    gfx->setTextColor(LIGHTGREY);
    gfx->setTextSize(2);
    gfx->setCursor(CX - 54, CY - 85);
    gfx->print("RPM x1000");

    // Nacrtaj novu kazaljku
    drawNeedle(currentAngle, RED);

    // Centralna kapica kazaljke
    gfx->fillCircle(CX, CY, 16, DARKGREY);
    gfx->drawCircle(CX, CY, 16, LIGHTGREY);
    gfx->fillCircle(CX, CY, 6, BLACK);

    prevAngle = currentAngle;
  }

  // Digitalni ispis tačnih obrtaja pri dnu (osvežava se samo kad se promeni broj)
  if (abs(rpm - prevRpm) >= 5) {
    gfx->fillRect(CX - 90, CY + 120, 180, 45, BLACK);

    uint16_t numColor = GREEN;
    if (rpm >= 6500) numColor = RED;
    else if (rpm >= 4500) numColor = YELLOW;

    gfx->setTextColor(numColor);
    gfx->setTextSize(4);

    // Centriranje teksta u odnosu na broj cifara
    int textOffset = (rpm < 10) ? 12 : (rpm < 100) ? 24 : (rpm < 1000) ? 36 : 48;
    gfx->setCursor(CX - textOffset, CY + 128);
    gfx->print(rpm);

    prevRpm = rpm;
  }

  // SHIFT LIGHT upozorenje iznad 7000 RPM
  bool shiftNow = (rpm >= 7000);
  if (shiftNow != prevShiftState) {
    if (shiftNow) {
      gfx->fillRoundRect(30, 30, 150, 50, 10, RED);
      gfx->setTextColor(WHITE);
      gfx->setTextSize(3);
      gfx->setCursor(58, 44);
      gfx->print("SHIFT!");
    } else {
      gfx->fillRect(28, 28, 155, 55, BLACK);
    }
    prevShiftState = shiftNow;
  }

  delay(15);
}
