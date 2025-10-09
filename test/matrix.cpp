#include <FastLED.h>

// --- Matrix Configuration ---
#define DATA_PIN 23
#define NUM_LEDS 63
#define BRIGHTNESS 64
#define MATRIX_WIDTH 7
#define MATRIX_HEIGHT 9

// --- LED Strip Definition ---
CRGB leds[NUM_LEDS];

// --- Animation State Variables ---
enum MatrixMode { EXPANDING, DISPLAYING_LETTERS };
MatrixMode currentMatrixMode = EXPANDING;
unsigned long expandStartTime = 0;
int currentLetterIndex = 0;
uint32_t noise_z = 0; // Time variable for the noise function

// --- Custom Color Palette Definition ---
// This creates a palette that smoothly transitions between the colors you wanted.
DEFINE_GRADIENT_PALETTE( custom_palette_gp ) {
  0,     0,   0, 255,   // Blue
  64,  255,   0,   0,   // Red
  128, 255, 255,   0,   // Yellow
  192, 255,  60,   0,   // Orange
  255,   0,   0, 255    // Blue
};
CRGBPalette16 customPalette = custom_palette_gp;

// --- Letter Bitmaps ---
const int numLetters = 3;
const bool letters[numLetters][7][5] = {
  { // U
    {true, false, false, false, true},{true, false, false, false, true},{true, false, false, false, true},
    {true, false, false, false, true},{true, false, false, false, true},{true, false, false, false, true},
    {false, true, true, true, false}
  },
  { // O
    {false, true, true, true, false},{true, false, false, false, true},{true, false, false, false, true},
    {true, false, false, false, true},{true, false, false, false, true},{true, false, false, false, true},
    {false, true, true, true, false}
  },
  { // M
    {true, true, false, true, true},{true, false, true, false, true},{true, false, true, false, true},
    {true, false, false, false, true},{true, false, false, false, true},{true, false, false, false, true},
    {true, false, false, false, true}
  }
};

// --- Setup ---
void setup() {
  FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(BRIGHTNESS);
  expandStartTime = millis();
}

// --- Helper function for matrix addressing ---
int XY(int x, int y) {
  if (x < 0 || x >= MATRIX_WIDTH || y < 0 || y >= MATRIX_HEIGHT) return -1;
  int index;
  if (y % 2 == 0) { // Even rows run RIGHT-to-LEFT
    index = (y * MATRIX_WIDTH) + (MATRIX_WIDTH - 1 - x);
  } else { // Odd rows run LEFT-to-RIGHT
    index = (y * MATRIX_WIDTH) + x;
  }
  return index;
}

// --- Animation Functions ---
void animateMatrixExpanding() {
  unsigned long elapsedTime = millis() - expandStartTime;
  int animationSpeed = 50;

  float centerX = (MATRIX_WIDTH - 1) / 2.0;
  float centerY = (MATRIX_HEIGHT - 1) / 2.0;

  for (int y = 0; y < MATRIX_HEIGHT; y++) {
    for (int x = 0; x < MATRIX_WIDTH; x++) {
      int ledIndex = XY(x, y);
      if (ledIndex == -1) continue;
      float dist = sqrt(pow(x - centerX, 2) + pow(y - centerY, 2));
      if (elapsedTime / animationSpeed >= dist) {
        leds[ledIndex] = CRGB::White;
      } else {
        leds[ledIndex] = CRGB::Black;
      }
    }
  }

  float maxDist = sqrt(pow(centerX, 2) + pow(centerY, 2));
  if (elapsedTime > (maxDist * animationSpeed) + 500) {
    currentMatrixMode = DISPLAYING_LETTERS;
  }
}

// Updated to use the custom palette and noise for the background
void displayLetter(const bool letter[7][5]) {
  uint8_t noise_scale = 20; // How "zoomed in" the noise pattern is. Higher is more detailed.

  int offsetX = (MATRIX_WIDTH - 5) / 2;
  int offsetY = (MATRIX_HEIGHT - 7) / 2;

  for (int y = 0; y < MATRIX_HEIGHT; y++) {
    for (int x = 0; x < MATRIX_WIDTH; x++) {
      int ledIndex = XY(x, y);
      if (ledIndex == -1) continue;

      // Check if the current LED is part of the letter's shape
      if (y >= offsetY && y < offsetY + 7 && x >= offsetX && x < offsetX + 5 && letter[y - offsetY][x - offsetX]) {
        // If it's part of the letter, turn it OFF
        leds[ledIndex] = CRGB::Black;
      } else {
        // Otherwise, it's the background. Calculate its color from the palette.
        uint8_t noise = inoise8(x * noise_scale, y * noise_scale, noise_z);
        leds[ledIndex] = ColorFromPalette(customPalette, noise);
      }
    }
  }
}

// --- Main Loop ---
void loop() {
  if (currentMatrixMode == EXPANDING) {
    animateMatrixExpanding();
  } else {
    EVERY_N_SECONDS(3) {
      currentLetterIndex = (currentLetterIndex + 1) % numLetters;
    }
    displayLetter(letters[currentLetterIndex]);
  }

  // Animate the noise pattern over time
  EVERY_N_MILLISECONDS(10) {
    noise_z++;
  }

  FastLED.show();
  FastLED.delay(16);
}