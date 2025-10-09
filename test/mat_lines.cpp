#include <FastLED.h>

// --- Global Configuration ---
#define DATA_PIN 23
#define NUM_LEDS 96         // UPDATED: 63 (matrix) + 33 (signal strip)
#define BRIGHTNESS 64
#define SIGNAL_LENGTH 3     // The number of LEDs in our signal pulse

// --- Matrix Configuration ---
#define MATRIX_WIDTH 7
#define MATRIX_HEIGHT 9

// --- LED Strip Definition ---
CRGB leds[NUM_LEDS];

// --- Animation State Variables ---
enum SystemState { MATRIX_INIT, RUNNING };
SystemState currentState = MATRIX_INIT;

enum MatrixLetterMode { LETTER_U, LETTER_O, LETTER_M };
MatrixLetterMode currentLetterMode = LETTER_U;

unsigned long expandStartTime = 0;
uint32_t noise_z = 0;
bool neuralNetworkActive = false; // The trigger for the main network

// --- Custom Color Palette for Matrix Background ---
DEFINE_GRADIENT_PALETTE( custom_palette_gp ) {
  0,     0,   0, 255,   // Blue
  64,  255,   0,   0,   // Red
  128, 255, 255,   0,   // Yellow
  192, 255,  60,   0,   // Orange
  255,   0,   0, 255    // Blue
};
CRGBPalette16 customPalette = custom_palette_gp;

// --- Signal Color Palette ---
const CRGB signalColors[SIGNAL_LENGTH] = {
  CRGB::OrangeRed,
  CRGB::DeepSkyBlue,
  CRGB::OrangeRed
};

// --- LED Segment Definitions ---
const int matrix_start = 0;
const int matrix_end = 62; // 9 rows * 7 LEDs/row = 63 LEDs (indices 0-62)

const int signal_strip_start = 63;
const int signal_strip_end = 95; // 33 LEDs long (indices 63-95)

// --- Signal Position Variable ---
int spreadingSignalPos = signal_strip_start;

// --- Letter Bitmaps ---
const int numLetters = 3;
const bool letters[numLetters][7][5] = { /* ... Letter data from previous version ... */ 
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
  Serial.begin(115200); // For debugging the trigger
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
    currentState = RUNNING; // Switch to the main running state
  }
}

void displayLetter(MatrixLetterMode mode) {
  uint8_t noise_scale = 20;
  int offsetX = (MATRIX_WIDTH - 5) / 2;
  int offsetY = (MATRIX_HEIGHT - 7) / 2;
  const bool (*letter)[5] = letters[mode];

  for (int y = 0; y < MATRIX_HEIGHT; y++) {
    for (int x = 0; x < MATRIX_WIDTH; x++) {
      int ledIndex = XY(x, y);
      if (ledIndex == -1) continue;
      if (y >= offsetY && y < offsetY + 7 && x >= offsetX && x < offsetX + 5 && letter[y - offsetY][x - offsetX]) {
        leds[ledIndex] = CRGB::Black;
      } else {
        uint8_t noise = inoise8(x * noise_scale, y * noise_scale, noise_z);
        leds[ledIndex] = ColorFromPalette(customPalette, noise);
      }
    }
  }
}

void updateSignalPosition(int& pos, int start, int end, bool& dummy_flag) {
    pos++;
    // Reset when the entire pulse has cleared the end boundary
    if (pos > end + SIGNAL_LENGTH) {
      pos = start;
    }
}

void drawSignalPulse(int headPos, int start, int end) {
  for (int i = 0; i < SIGNAL_LENGTH; i++) {
    int currentLedPos = headPos - i; // Tail extends backward
    if (currentLedPos >= start && currentLedPos <= end) {
      leds[currentLedPos] = signalColors[i];
    }
  }
}

// --- Main Loop ---
void loop() {
  // Clear all LEDs at the beginning of each frame
  FastLED.clear();

  if (currentState == MATRIX_INIT) {
    animateMatrixExpanding();
  } 
  else if (currentState == RUNNING) {
    // --- 1. Animate the Matrix (Letters and Palette) ---
    EVERY_N_SECONDS(3) {
      currentLetterMode = (MatrixLetterMode)((currentLetterMode + 1) % numLetters);
    }
    displayLetter(currentLetterMode);

    // --- 2. Animate the Spreading Signal ---
    bool dummy_bool = false; // Not needed for this signal but function expects it
    EVERY_N_MILLISECONDS(60) {
      updateSignalPosition(spreadingSignalPos, signal_strip_start, signal_strip_end, dummy_bool);
    }
    drawSignalPulse(spreadingSignalPos, signal_strip_start, signal_strip_end);

    // --- 3. Trigger for the Neural Network ---
    // Check if the head of the pulse has reached the 11th LED (index 63 + 10)
    if (!neuralNetworkActive && spreadingSignalPos >= (signal_strip_start + 10)) {
      neuralNetworkActive = true;
      Serial.println("Neural Network Activated!"); // For debugging
    }

    // --- 4. Placeholder for Neural Network Animation ---
    if (neuralNetworkActive) {
      //
      
      // ALL THE NEURAL NETWORK ANIMATION CODE (neurons, links, etc.)
      // WILL GO INSIDE THIS BLOCK.
      //
      // For now, let's light up the first LED of the (future) network green to show it's active.
      // leds[signal_strip_end + 1] = CRGB::Green; 
    }
  }

  // Animate the matrix noise pattern over time
  EVERY_N_MILLISECONDS(10) {
    noise_z++;
  }

  FastLED.show();
}
