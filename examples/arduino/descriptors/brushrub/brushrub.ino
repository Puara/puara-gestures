// Puara Gestures - Brush and Rub example
// Turns the position of a finger on a touch strip into two motion features
// using puara_gestures::BrushRubDetector:
//   - brush : signed speed, positive in one direction and negative in the other
//   - rub   : unsigned speed, grows with movement in either direction
//
// Both values come from a leaky integrator, so they rise while the finger
// moves and fall back to 0 shortly after it stops. A jump of more than one
// unit between two updates (a new touch somewhere else on the strip) counts
// as no movement.
//
// Brush and Rub can also be used on their own, with the same update() call:
//   puara_gestures::Brush brush;   brush.update(position);   brush.value
//   puara_gestures::Rub rub;       rub.update(position);     rub.value
// They also accept a tied variable: puara_gestures::Brush brush{&position};
//
// For a whole touch array (several fingers at once), see the touchArray example.
//
// Open the Arduino Serial Plotter to see both features as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::BrushRubDetector brushRub;

// Placeholder: replace with the finger position read from your touch sensor,
// in stripes (or any unit where neighbouring readings differ by less than 1).
// Here a finger slides back and forth for 4 seconds, then rests for 2 seconds.
double readTouchPosition() {
  static double position = 8.0;
  const double t = fmod(millis() / 1000.0, 6.0);
  if (t < 4.0) {
    position = 8.0 + 6.0 * sin(t * 1.5);
  }
  return position;
}

void setup() {
  Serial.begin(115200);
  Serial.println("brush,rub");
}

void loop() {
  double position = readTouchPosition();

  brushRub.update(position);  // updates brush and rub from the same input

  Serial.print(brushRub.brush.value, 4);  Serial.print(",");
  Serial.println(brushRub.rub.value, 4);

  delay(10);  // ~100 Hz update rate
}
