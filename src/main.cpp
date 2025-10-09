#include <FastLED.h>

// --- Global Configuration ---
#define BRIGHTNESS 64
#define SIGNAL_LENGTH 3

// --- Strip 1: Matrix and Spreading Signal ---
#define DATA_PIN 23
#define NUM_LEDS 96 // 63 (matrix) + 33 (signal strip)
#define MATRIX_WIDTH 7
#define MATRIX_HEIGHT 9

// --- Strip 2: Neural Network Layer 1 ---
#define NN_DATA_PIN_L1 22
#define NN_TOTAL_LEDS_L1 32 // 7 neuron + 25 link

// --- Strip 3: Neural Network Layer 2 ---
#define NN_DATA_PIN_L2 21
#define NN_TOTAL_LEDS_L2 33 // 7 neuron + 26 link

// --- Strip 4: Neural Network Layer 3 ---
#define NN_DATA_PIN_L3 19
#define NN_TOTAL_LEDS_L3 25 // 7 neuron + 18 link

// --- Strip 5: Neural Network Layer 4 ---
#define NN_DATA_PIN_L4 18
#define NN_TOTAL_LEDS_L4 28 // 7 neuron + 21 link

// --- Strip 6: Neural Network Layer 5 (Output) ---
#define NN_DATA_PIN_L5 5
#define NN_TOTAL_LEDS_L5 7 // 7 neuron only

// --- LED Strip Definitions ---
CRGB leds[NUM_LEDS];
CRGB leds_nn_l1[NN_TOTAL_LEDS_L1];
CRGB leds_nn_l2[NN_TOTAL_LEDS_L2];
CRGB leds_nn_l3[NN_TOTAL_LEDS_L3];
CRGB leds_nn_l4[NN_TOTAL_LEDS_L4];
CRGB leds_nn_l5[NN_TOTAL_LEDS_L5];

// --- Animation State Variables ---
enum SystemState { MATRIX_INIT, RUNNING };
SystemState currentState = MATRIX_INIT;
enum MatrixLetterMode { LETTER_U, LETTER_O, LETTER_M };
MatrixLetterMode currentLetterMode = LETTER_U;
unsigned long expandStartTime = 0;
uint32_t noise_z = 0;
uint8_t gHue = 0;

// --- Activation Triggers for Neural Network Layers ---
bool layer1Active = false; // Renamed from neuralNetworkActive
bool layer2Active = false;
bool layer3Active = false;
bool layer4Active = false;
bool layer5Active = false;

// --- Custom Color Palettes ---
DEFINE_GRADIENT_PALETTE( custom_palette_gp ) { /* ... Palette data ... */ 
  0,     0,   0, 255,   // Blue
  64,  255,   0,   0,   // Red
  128, 255, 255,   0,   // Yellow
  192, 255,  60,   0,   // Orange
  255,   0,   0, 255    // Blue
};
CRGBPalette16 customPalette = custom_palette_gp;
const CRGB signalColors[SIGNAL_LENGTH] = { CRGB::OrangeRed, CRGB::DeepSkyBlue, CRGB::OrangeRed };

// --- LED Segment Definitions ---
const int matrix_start = 0, matrix_end = 62;
const int signal_strip_start = 63, signal_strip_end = 95;

// Layer 1
const int nn_l1_neuron_start = 0, nn_l1_neuron_end = 6;
const int nn_l1_link_start = 7, nn_l1_link_end = 31;
// Layer 2
const int nn_l2_neuron_start = 0, nn_l2_neuron_end = 6;
const int nn_l2_link_start = 7, nn_l2_link_end = 32;
// Layer 3
const int nn_l3_neuron_start = 0, nn_l3_neuron_end = 6;
const int nn_l3_link_start = 7, nn_l3_link_end = 24;
// Layer 4
const int nn_l4_neuron_start = 0, nn_l4_neuron_end = 6;
const int nn_l4_link_start = 7, nn_l4_link_end = 27;
// Layer 5
const int nn_l5_neuron_start = 0, nn_l5_neuron_end = 6;

// --- Signal Position Variables ---
int spreadingSignalPos = signal_strip_start;
int nnSignalPos_l1 = nn_l1_link_start;
int nnSignalPos_l2 = nn_l2_link_start;
int nnSignalPos_l3 = nn_l3_link_start;
int nnSignalPos_l4 = nn_l4_link_start;

// --- Letter Bitmaps ---
const int numLetters = 3;
const bool letters[numLetters][7][5] = { /* ... Letter data ... */ 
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
  FastLED.addLeds<WS2812B, NN_DATA_PIN_L1, GRB>(leds_nn_l1, NN_TOTAL_LEDS_L1);
  FastLED.addLeds<WS2812B, NN_DATA_PIN_L2, GRB>(leds_nn_l2, NN_TOTAL_LEDS_L2);
  FastLED.addLeds<WS2812B, NN_DATA_PIN_L3, GRB>(leds_nn_l3, NN_TOTAL_LEDS_L3);
  FastLED.addLeds<WS2812B, NN_DATA_PIN_L4, GRB>(leds_nn_l4, NN_TOTAL_LEDS_L4);
  FastLED.addLeds<WS2812B, NN_DATA_PIN_L5, GRB>(leds_nn_l5, NN_TOTAL_LEDS_L5);
  
  FastLED.setBrightness(BRIGHTNESS);
  expandStartTime = millis();
  Serial.begin(115200);
}

// --- Helper & Generic Animation Functions ---
int XY(int x, int y) { /* ... No changes ... */ 
  if (x < 0 || x >= MATRIX_WIDTH || y < 0 || y >= MATRIX_HEIGHT) return -1;
  int index;
  if (y % 2 == 0) { index = (y * MATRIX_WIDTH) + (MATRIX_WIDTH - 1 - x); } 
  else { index = (y * MATRIX_WIDTH) + x; }
  return index;
}
void drawRainbow(CRGB* targetLeds, int start, int end, uint8_t initialHue) { /* ... No changes ... */ 
    fill_rainbow(&targetLeds[start], end - start + 1, initialHue, 7);
}
void updateSignalPosition(int& pos, int start, int end) { /* ... No changes ... */ 
    pos++;
    if (pos > end + SIGNAL_LENGTH) {
      pos = start;
    }
}
void drawSignalPulse(CRGB* targetLeds, int headPos, int start, int end) { /* ... No changes ... */ 
  for (int i = 0; i < SIGNAL_LENGTH; i++) {
    int currentLedPos = headPos - i;
    if (currentLedPos >= start && currentLedPos <= end) {
      targetLeds[currentLedPos] = signalColors[i];
    }
  }
}
void animateMatrixExpanding() { /* ... No changes ... */ 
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
    currentState = RUNNING;
  }
}
void displayLetter(MatrixLetterMode mode) { /* ... No changes ... */ 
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

// Function to handle ALL neural network animations
void animateNeuralNetwork() {
  // Layer 1 Animation
  if (layer1Active) {
    drawRainbow(leds_nn_l1, nn_l1_neuron_start, nn_l1_neuron_end, gHue);
    updateSignalPosition(nnSignalPos_l1, nn_l1_link_start, nn_l1_link_end);
    drawSignalPulse(leds_nn_l1, nnSignalPos_l1, nn_l1_link_start, nn_l1_link_end);
    // Trigger for Layer 2
    if (!layer2Active && nnSignalPos_l1 >= nn_l1_link_end) {
      layer2Active = true;
    }
  }

  // Layer 2 Animation
  if (layer2Active) {
    drawRainbow(leds_nn_l2, nn_l2_neuron_start, nn_l2_neuron_end, gHue + 30);
    updateSignalPosition(nnSignalPos_l2, nn_l2_link_start, nn_l2_link_end);
    drawSignalPulse(leds_nn_l2, nnSignalPos_l2, nn_l2_link_start, nn_l2_link_end);
    // Trigger for Layer 3
    if (!layer3Active && nnSignalPos_l2 >= nn_l2_link_end) {
      layer3Active = true;
    }
  }

  // Layer 3 Animation
  if (layer3Active) {
    drawRainbow(leds_nn_l3, nn_l3_neuron_start, nn_l3_neuron_end, gHue + 60);
    updateSignalPosition(nnSignalPos_l3, nn_l3_link_start, nn_l3_link_end);
    drawSignalPulse(leds_nn_l3, nnSignalPos_l3, nn_l3_link_start, nn_l3_link_end);
    // Trigger for Layer 4
    if (!layer4Active && nnSignalPos_l3 >= nn_l3_link_end) {
      layer4Active = true;
    }
  }

  // Layer 4 Animation
  if (layer4Active) {
    drawRainbow(leds_nn_l4, nn_l4_neuron_start, nn_l4_neuron_end, gHue + 90);
    updateSignalPosition(nnSignalPos_l4, nn_l4_link_start, nn_l4_link_end);
    drawSignalPulse(leds_nn_l4, nnSignalPos_l4, nn_l4_link_start, nn_l4_link_end);
    // Trigger for Layer 5
    if (!layer5Active && nnSignalPos_l4 >= nn_l4_link_end) {
      layer5Active = true;
    }
  }

  // Layer 5 Animation (Output Layer, no link)
  if (layer5Active) {
    drawRainbow(leds_nn_l5, nn_l5_neuron_start, nn_l5_neuron_end, gHue + 120);
  }
}

// --- Main Loop ---
void loop() {
  // Clear all strips
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  if (layer1Active) fill_solid(leds_nn_l1, NN_TOTAL_LEDS_L1, CRGB::Black);
  if (layer2Active) fill_solid(leds_nn_l2, NN_TOTAL_LEDS_L2, CRGB::Black);
  if (layer3Active) fill_solid(leds_nn_l3, NN_TOTAL_LEDS_L3, CRGB::Black);
  if (layer4Active) fill_solid(leds_nn_l4, NN_TOTAL_LEDS_L4, CRGB::Black);
  if (layer5Active) fill_solid(leds_nn_l5, NN_TOTAL_LEDS_L5, CRGB::Black);

  if (currentState == MATRIX_INIT) {
    animateMatrixExpanding();
  } 
  else if (currentState == RUNNING) {
    // 1. Animate Matrix & Spreading Signal
    EVERY_N_SECONDS(3) { currentLetterMode = (MatrixLetterMode)((currentLetterMode + 1) % numLetters); }
    displayLetter(currentLetterMode);
    
    updateSignalPosition(spreadingSignalPos, signal_strip_start, signal_strip_end);
    drawSignalPulse(leds, spreadingSignalPos, signal_strip_start, signal_strip_end);

    // 2. Trigger for the Neural Network Layer 1
    if (!layer1Active && spreadingSignalPos >= (signal_strip_start + 10)) {
      layer1Active = true;
      Serial.println("Neural Network Activated!");
    }

    // 3. Run ALL Neural Network Layer Animations (this is timed inside the function)
    EVERY_N_MILLISECONDS(60) {
        animateNeuralNetwork();
    }
  }

  // Animate global variables
  EVERY_N_MILLISECONDS(20) { gHue++; }
  EVERY_N_MILLISECONDS(10) { noise_z++; }

  // This single command updates ALL LED strips at the same time
  FastLED.show();
}

