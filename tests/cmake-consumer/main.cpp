// Links against puara::gestures and touches each kind of dependency:
// the compiled IMU filter (Tilt), Boost (CircularBuffer, Unwrap) and a
// header-only descriptor (Pointer).
#include <puara/gestures.h>

#include <cmath>
#include <cstdio>

int main()
{
  using namespace puara_gestures;

  Tilt tilt;
  const double t = tilt.tilt({0.0, 0.0, 1.0}, {0.0, 0.0, 0.0}, {0.3, 0.0, 0.5}, 0.01);

  utils::CircularBuffer<double> buffer;
  buffer.add(1.0);
  buffer.add(2.0);

  utils::Unwrap unwrap(-M_PI, M_PI);
  unwrap.unwrap(3.0);
  const double unwrapped = unwrap.unwrap(-3.0);

  Pointer pointer;
  pointer.updateW3C(90.0, 0.0, 0.0);

  std::printf("tilt %f, unwrapped %f, azimuth %f\n", t, unwrapped, pointer.azimuth);

  const bool ok = std::isfinite(t) && unwrapped > M_PI
                  && std::fabs(pointer.azimuth + 90.0) < 1e-9;
  return ok ? 0 : 1;
}
