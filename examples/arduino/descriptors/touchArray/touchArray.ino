// Puara Gestures - Touch array example
// Reads a strip of capacitive touch stripes (each one touched or not) with
// puara_gestures::TouchArrayGestureDetector and reports:
//   - how much of the strip is touched, overall and in its top, middle and
//     bottom regions (each between 0 and 1)
//   - brush and rub motion averaged over every finger (blob) on the strip
//
// The detector finds each group of neighbouring touched stripes (a blob),
// follows where each blob starts, and runs a Brush and a Rub on that position.
// See the brushrub example for what the two features mean.
//
// Template parameters:
//   - maxNumBlobs   : how many fingers the detector follows at once
//   - touchSizeEdge : how many stripes form the top region, and the bottom one
//
// Open the Arduino Serial Plotter to see the outputs as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

constexpr int touchSize     = 16;  // number of stripes on the strip
constexpr int maxNumBlobs   = 4;
constexpr int touchSizeEdge = 4;

int touchArray[touchSize] = {0};  // 1 = stripe touched, 0 = not touched

puara_gestures::TouchArrayGestureDetector<maxNumBlobs, touchSizeEdge> touch;

// Placeholder: replace with your touch sensor read, writing 1 or 0 per stripe.
// Here a finger two stripes wide slides along the strip and back, and a
// second finger rests on the last two stripes.
void readTouchArray(int* stripes, int size) {
  const double t = millis() / 1000.0;
  const int finger = (int)round(6.0 + 5.0 * sin(t * 1.2));
  for (int i = 0; i < size; ++i) {
    stripes[i] = (i == finger || i == finger + 1 || i >= size - 2) ? 1 : 0;
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("total,top,middle,bottom,brush,rub");
}

void loop() {
  readTouchArray(touchArray, touchSize);

  touch.update(touchArray, touchSize);

  Serial.print(touch.totalTouchAverage);   Serial.print(",");
  Serial.print(touch.topTouchAverage);     Serial.print(",");
  Serial.print(touch.middleTouchAverage);  Serial.print(",");
  Serial.print(touch.bottomTouchAverage);  Serial.print(",");
  Serial.print(touch.totalBrush, 4);       Serial.print(",");
  Serial.println(touch.totalRub, 4);

  delay(10);  // ~100 Hz update rate
}
