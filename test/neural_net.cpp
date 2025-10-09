#include <FastLED.h>

// --- Configuration ---
#define NUM_LEDS 185   // Total number of LEDs in the daisy chain
#define DATA_PIN 23    // A safe GPIO pin on the ESP32.
#define BRIGHTNESS 64  // Set a safe brightness (0-255)
#define SIGNAL_LENGTH 3 // The number of LEDs in our signal pulse

// --- LED Strip Definition ---
CRGB leds[NUM_LEDS];

// --- Signal Color Palette ---
// The colors for our 3-LED pulse, from head to tail.
const CRGB signalColors[SIGNAL_LENGTH] = {
  CRGB::OrangeRed,
  CRGB::DeepSkyBlue,
  CRGB::OrangeRed
};

// --- LED Segment Definitions ---
const int neuron_a_start = 0,   neuron_a_end = 6;
const int neuron_b_start = 64,  neuron_b_end = 70;
const int neuron_c_start = 153, neuron_c_end = 159;
const int neuron_d_start = 96,  neuron_d_end = 102;
const int neuron_e_start = 32,  neuron_e_end = 38;

const int link_1_start = 7,   link_1_end = 31;
const int link_2_start = 39,  link_2_end = 63;
const int link_3_start = 71,  link_3_end = 95;
const int link_4_start = 103, link_4_end = 127;
const int link_5_start = 128, link_5_end = 152;
const int link_6_start = 160, link_6_end = 184;

// --- Animation State Variables ---
uint8_t gHue = 0; // Global hue for rainbow patterns

// Signal positions (tracks the "head" of the pulse)
int signalPos1 = link_1_start;
int signalPos2 = link_2_end;
int signalPos3 = link_3_start;
int signalPos4 = link_4_end;
int signalPos5 = link_5_start;
int signalPos6 = link_6_end;

bool neuron_c_active = false, neuron_d_active = false, neuron_e_active = false;

void setup() {
  FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(BRIGHTNESS);
}

// --- Animation Functions ---

void drawRainbow(int start, int end) {
  fill_rainbow(&leds[start], end - start + 1, gHue, 7);
}

void updateSignalPosition(int& pos, int start, int end, bool reverse, bool& targetNeuronActive) {
  if (reverse) {
    pos--;
    // Reset when the entire pulse has cleared the start boundary
    if (pos < start - SIGNAL_LENGTH) {
      targetNeuronActive = true;
      pos = end;
    }
  } else {
    pos++;
    // Reset when the entire pulse has cleared the end boundary
    if (pos > end + SIGNAL_LENGTH) {
      targetNeuronActive = true;
      pos = start;
    }
  }
}

/**
 * Draws the multi-LED signal pulse.
 * This function automatically handles the "ramp-up" and "ramp-down" effect
 * by only drawing the parts of the pulse that are within the link's boundaries.
 */
void drawSignalPulse(int headPos, int start, int end, bool reverse) {
  for (int i = 0; i < SIGNAL_LENGTH; i++) {
    int currentLedPos;
    // Determine the position of this segment of the pulse
    if (reverse) {
      currentLedPos = headPos + i; // Tail extends forward
    } else {
      currentLedPos = headPos - i; // Tail extends backward
    }

    // Check if this segment is within the visible boundaries of the link
    if (currentLedPos >= start && currentLedPos <= end) {
      leds[currentLedPos] = signalColors[i];
    }
  }
}

void loop() {
  // 1. Clear all LEDs to black
  FastLED.clear();

  // 2. Animate active neurons with a rainbow pattern
  drawRainbow(neuron_a_start, neuron_a_end);
  drawRainbow(neuron_b_start, neuron_b_end);
  if (neuron_c_active) drawRainbow(neuron_c_start, neuron_c_end);
  if (neuron_d_active) drawRainbow(neuron_d_start, neuron_d_end);
  if (neuron_e_active) drawRainbow(neuron_e_start, neuron_e_end);

  // 3. Update the signal head positions based on a timer
  EVERY_N_MILLISECONDS(60) {
    updateSignalPosition(signalPos1, link_1_start, link_1_end, false, neuron_e_active);
    updateSignalPosition(signalPos2, link_2_start, link_2_end, true,  neuron_e_active);
    updateSignalPosition(signalPos3, link_3_start, link_3_end, false, neuron_d_active);
    updateSignalPosition(signalPos4, link_4_start, link_4_end, true,  neuron_d_active);
    updateSignalPosition(signalPos5, link_5_start, link_5_end, false, neuron_c_active);
    updateSignalPosition(signalPos6, link_6_start, link_6_end, true,  neuron_c_active);
  }

  // 4. Draw the signal pulses at their current positions
  drawSignalPulse(signalPos1, link_1_start, link_1_end, false); // a -> e
  drawSignalPulse(signalPos2, link_2_start, link_2_end, true);  // e -> b
  drawSignalPulse(signalPos3, link_3_start, link_3_end, false); // b -> d
  drawSignalPulse(signalPos4, link_4_start, link_4_end, true);  // d -> a
  drawSignalPulse(signalPos5, link_5_start, link_5_end, false); // a -> c
  drawSignalPulse(signalPos6, link_6_start, link_6_end, true);  // c -> b

  // 5. Update the global hue for the next frame to keep rainbows moving
  EVERY_N_MILLISECONDS(20) { gHue++; }

  // 6. Push the calculated colors to the LED strip
  FastLED.show();
}