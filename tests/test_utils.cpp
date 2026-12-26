#include <catch2/catch_all.hpp>
#include <cmath>
#include <cstdint>
#include <puara/utils.h>
#include <thread>
#include <type_traits>

using namespace Catch;
using namespace puara_gestures::utils;

// utils.h

TEST_CASE("arrayAverage works for ranges", "[utils]")
{
    const int data[] = {1, 2, 3, 4, 5};

    REQUIRE(arrayAverage(data, 0, 5) == Approx(3.0f));
    REQUIRE(arrayAverage(data, 1, 4) == Approx(3.0f));
    REQUIRE(arrayAverage(data, 2, 3) == Approx(3.0f));
    REQUIRE(arrayAverage(data, 0, 0) == Approx(0.0f));
    REQUIRE(arrayAverage(data, 3, 3) == Approx(0.0f));
}

TEST_CASE("arrayAverageZero ignores zeros", "[utils]")
{
    double data1[] = {0.0, 0.0, 0.0};
    REQUIRE(arrayAverageWithoutZero(data1, 3) == Approx(0.0));

    double data2[] = {1.0, 0.0, 3.0, 0.0, 5.0};
    REQUIRE(arrayAverageWithoutZero(data2, 5) == Approx((1.0 + 3.0 + 5.0) / 3.0));

    double data3[] = {2.0, 4.0, 6.0};
    REQUIRE(arrayAverageWithoutZero(data3, 3) == Approx((2.0 + 4.0 + 6.0) / 3.0));
}

TEST_CASE("bitShiftArrayL works as shift register with carry from next cell", "[utils]")
{
    int orig[] = {1, 1, 0, 0};
    int shifted[4] = {0};

    bitShiftArrayL(orig, shifted, 4, 1);

    REQUIRE(shifted[0] == ((orig[0] << 1) | (orig[1] >> 7)));
    REQUIRE(shifted[1] == ((orig[1] << 1) | (orig[2] >> 7)));
    REQUIRE(shifted[2] == ((orig[2] << 1) | (orig[3] >> 7)));
    REQUIRE(shifted[3] == (orig[3] << 1));

    int shifted2[4] = {0};
    bitShiftArrayL(orig, shifted2, 4, 2);

    int oneShift[4] = {0};
    bitShiftArrayL(orig, oneShift, 4, 1);

    int expected2[4];
    for (int i = 0; i < 4; ++i) {
        if (i == 3) {
            expected2[i] = (oneShift[i] << 1);
        } else {
            expected2[i] = (oneShift[i] << 1) | (oneShift[i + 1] >> 7);
        }
    }

    for (int i = 0; i < 4; ++i) {
        REQUIRE(shifted2[i] == expected2[i]);
    }
}
TEST_CASE("unit conversion helpers", "[utils]")
{
    using namespace puara_gestures::utils::convert;

    REQUIRE(g_to_ms2(1.0) == Approx(9.80665));
    REQUIRE(ms2_to_g(9.80665) == Approx(1.0));

    REQUIRE(dps_to_rads(180.0) == Approx(M_PI));
    REQUIRE(rads_to_dps(M_PI) == Approx(180.0));

    REQUIRE(gauss_to_tesla(10000.0) == Approx(1.0));
    REQUIRE(tesla_to_gauss(1.0) == Approx(10000.0));
}

TEST_CASE("spheric_to_cartesian and cartesian_to_spheric round trip", "[utils]")
{
    using namespace puara_gestures::utils::convert;

    puara_gestures::Spherical p0{};
    p0.azimuth = M_PI/2.0;
    p0.elevation = M_PI/2.0;
    p0.distance = 1.0;
    auto c0 = spheric_to_cartesian(p0);
    REQUIRE(c0.x == Approx(0.0).margin(1e-15));
    REQUIRE(c0.y == Approx(1.0));
    REQUIRE(c0.z == Approx(0.0).margin(1e-15));

    puara_gestures::Spherical p1{};
    p1.azimuth = M_PI;
    p1.elevation = M_PI;
    p1.distance = 1.0;
    auto c1 = spheric_to_cartesian(p1);
    REQUIRE(c1.x == Approx(0.0).margin(1e-15));
    REQUIRE(c1.y == Approx(0.0).margin(1e-15));
    REQUIRE(c1.z == Approx(-1.0));

    puara_gestures::Spherical p2{};
    p2.azimuth = M_PI;
    p2.elevation = M_PI/4;
    p2.distance = 1.0;
    auto c2 = spheric_to_cartesian(p2);
    REQUIRE(c2.x == Approx(-0.7071));
    REQUIRE(c2.y == Approx(0.0).margin(1e-15));
    REQUIRE(c2.z == Approx(0.7071));

    puara_gestures::Coord3D c3{0.0, 1.0, 0.0};
    auto p3 = cartesian_to_spheric(c3);
    REQUIRE(p3.r == Approx(1.0));
    REQUIRE(p3.elevation == Approx(M_PI/2.0));
    REQUIRE(p3.azimuth == Approx(M_PI/2.0));

    puara_gestures::Coord3D c4{1.0, 1.0, 1.0};
    auto p4 = cartesian_to_spheric(c4);
    REQUIRE(p4.r == Approx(sqrt(3.0)));
    REQUIRE(p4.elevation == Approx(atan(sqrt(2.0))));
    REQUIRE(p4.azimuth == Approx(M_PI/4.0));

    // round-trip conversion
    puara_gestures::Spherical p5{};
    p5.azimuth = 2.0;
    p5.elevation = M_PI/6.0;
    p5.distance = M_PI/4.0;
    auto c5 = spheric_to_cartesian(p5);
    auto p5rt = cartesian_to_spheric(c5);
    REQUIRE(p5rt.r == Approx(p5.r));
    REQUIRE(p5rt.elevation == Approx(p5.elevation));
    REQUIRE(p5rt.azimuth == Approx(p5.azimuth));
}

TEST_CASE("phased spherical/cartesian round trip", "[utils]")
{
    using namespace puara_gestures::utils::convert;

    puara_gestures::Spherical p0{};
    p0.azimuth = M_PI / 2.0;
    p0.elevation = M_PI / 6.0;
    p0.distance = 2.0;

    auto c0 = phased_spheric_to_cartesian(p0);
    REQUIRE(c0.x == Approx(2.0 * cos(M_PI / 6.0) * cos(M_PI / 2.0)));
    REQUIRE(c0.y == Approx(2.0 * cos(M_PI / 6.0) * sin(M_PI / 2.0)));
    REQUIRE(c0.z == Approx(2.0 * sin(M_PI / 6.0)));

    auto p0rt = phased_cartesian_to_spheric(c0);
    REQUIRE(p0rt.r == Approx(p0.distance));
    REQUIRE(p0rt.elevation == Approx(p0.elevation));
    REQUIRE(p0rt.azimuth == Approx(p0.azimuth));

    // check primary x-axis convention: elevation=0 and azimuth=0 should map to (r,0,0)
    puara_gestures::Spherical p1{};
    p1.azimuth = 0.0;
    p1.elevation = 0.0;
    p1.distance = 1.0;
    auto c1 = phased_spheric_to_cartesian(p1);
    REQUIRE(c1.x == Approx(1.0));
    REQUIRE(c1.y == Approx(0.0).margin(1e-15));
    REQUIRE(c1.z == Approx(0.0).margin(1e-15));

    auto p1rt = phased_cartesian_to_spheric(c1);
    REQUIRE(p1rt.azimuth == Approx(0.0).margin(1e-15));
    REQUIRE(p1rt.elevation == Approx(0.0).margin(1e-15));
}

//blobDetector.h
TEST_CASE("BlobDetector handles empty array", "[blobDetector]")
{
    puara_gestures::BlobDetector<4> detector;
    int data[] = {0, 0, 0, 0};

    detector.detect1D(data, 4);

    REQUIRE(detector.blobCount == 0);
}

TEST_CASE("BlobDetector finds a single blob", "[blobDetector]")
{
    puara_gestures::BlobDetector<4> detector;
    int data[] = {0, 1, 1, 1, 0};

    detector.detect1D(data, 5);

    REQUIRE(detector.blobCount == 1);
    REQUIRE(detector.blobStartPos[0] == 1);
    REQUIRE(detector.blobSize[0] == 3);
    REQUIRE(detector.blobCenter[0] == Approx(2.0));
}

TEST_CASE("BlobDetector finds multiple blobs and stops at maxNumBlobs", "[blobDetector]")
{
    puara_gestures::BlobDetector<2> detector;
    int data[] = {1, 1, 0, 1, 0, 1, 1};

    detector.detect1D(data, 7);

    REQUIRE(detector.blobCount == 2);
    REQUIRE(detector.blobStartPos[0] == 0);
    REQUIRE(detector.blobSize[0] == 2);
    REQUIRE(detector.blobCenter[0] == Approx(0.5));

    REQUIRE(detector.blobStartPos[1] == 3);
    REQUIRE(detector.blobSize[1] == 1);
    REQUIRE(detector.blobCenter[1] == Approx(3.0));
}

TEST_CASE("BlobDetector tracks prevBlobStartPos", "[blobDetector]")
{
    puara_gestures::BlobDetector<3> detector;
    int data1[] = {0, 1, 1, 0, 1};
    int data2[] = {1, 1, 0, 0, 1};

    detector.detect1D(data1, 5);
    REQUIRE(detector.blobCount == 2);

    detector.detect1D(data2, 5);
    REQUIRE(detector.blobCount == 2);
    REQUIRE(detector.prevBlobStartPos[0] == 1);
    REQUIRE(detector.prevBlobStartPos[1] == 4);
}

TEST_CASE("BlobDetector handles full array blob", "[blobDetector]")
{
    puara_gestures::BlobDetector<4> detector;
    int data[] = {1, 1, 1, 1};

    detector.detect1D(data, 4);

    REQUIRE(detector.blobCount == 1);
    REQUIRE(detector.blobStartPos[0] == 0);
    REQUIRE(detector.blobSize[0] == 4);
    REQUIRE(detector.blobCenter[0] == Approx(1.5));
}
// calibration.h not is this file

// gyroCalibration.h
TEST_CASE("GyroCalibration averages still readings into a bias", "[utils][gyroCalibration]")
{
    puara_gestures::utils::GyroCalibration cal(4, 1.0);
    CHECK_FALSE(cal.calibrated);

    // x alternates 1 and 3 (mean 2, population std dev 1), y is constant.
    const puara_gestures::Coord3D readings[] = {
        {1.0, -0.5, 0.25}, {3.0, -0.5, 0.25}, {1.0, -0.5, 0.75}, {3.0, -0.5, 0.75}};
    CHECK_FALSE(cal.update(readings[0]));
    CHECK_FALSE(cal.update(readings[1]));
    CHECK_FALSE(cal.update(readings[2]));
    CHECK(cal.count() == 3);
    CHECK(cal.update(readings[3]));

    CHECK(cal.calibrated);
    CHECK_FALSE(cal.rejected);
    CHECK(cal.count() == 0);
    CHECK(cal.bias.x == Approx(2.0));
    CHECK(cal.bias.y == Approx(-0.5));
    CHECK(cal.bias.z == Approx(0.5));
    CHECK(cal.stdDev.x == Approx(1.0));
    CHECK(cal.stdDev.y == Approx(0.0).margin(1e-12));
    CHECK(cal.stdDev.z == Approx(0.25));

    const auto corrected = cal.apply({2.5, -0.5, 0.0});
    CHECK(corrected.x == Approx(0.5));
    CHECK(corrected.y == Approx(0.0).margin(1e-12));
    CHECK(corrected.z == Approx(-0.5));
}

TEST_CASE("GyroCalibration rejects an attempt where the device moved", "[utils][gyroCalibration]")
{
    puara_gestures::utils::GyroCalibration cal(50, 1.0);

    // A still attempt around a bias of (0.4, -1.2, 0.1) deg/s.
    for (int i = 0; i < 50; ++i)
    {
        const double noise = (i % 2 == 0) ? 0.1 : -0.1;
        cal.update({0.4 + noise, -1.2 - noise, 0.1 + noise});
    }
    REQUIRE(cal.calibrated);
    CHECK(cal.bias.x == Approx(0.4));
    CHECK(cal.bias.y == Approx(-1.2));
    CHECK(cal.bias.z == Approx(0.1));

    // The same bias with a 30 deg/s swing on y for 10 readings.
    bool accepted = false;
    for (int i = 0; i < 50; ++i)
    {
        const double swing = (i >= 20 && i < 30) ? 30.0 : 0.0;
        accepted = cal.update({0.9, -1.2 + swing, 0.1});
    }
    CHECK_FALSE(accepted);
    CHECK(cal.rejected);
    CHECK(cal.stdDev.y > 1.0);
    // The rejected attempt keeps the bias of the accepted one.
    CHECK(cal.bias.x == Approx(0.4));
    CHECK(cal.count() == 0);

    // The next update starts a new attempt and clears rejected.
    cal.update({0.4, -1.2, 0.1});
    CHECK_FALSE(cal.rejected);
    CHECK(cal.count() == 1);
}

TEST_CASE("GyroCalibration restart, reset and a sample count of 0", "[utils][gyroCalibration]")
{
    puara_gestures::utils::GyroCalibration cal(3, 1.0);
    cal.update({5.0, 5.0, 5.0});
    cal.update({5.0, 5.0, 5.0});
    cal.restart();
    CHECK(cal.count() == 0);
    CHECK_FALSE(cal.calibrated);

    // A sample count of 0 is treated as 1.
    cal.samples = 0;
    CHECK(cal.update({1.0, 2.0, 3.0}));
    CHECK(cal.bias.z == Approx(3.0));

    cal.reset();
    CHECK_FALSE(cal.calibrated);
    CHECK(cal.bias.x == 0.0);
    CHECK(cal.apply({1.0, 2.0, 3.0}).y == 2.0);
}

TEST_CASE("GyroCalibration stays accurate with a large offset", "[utils][gyroCalibration]")
{
    // Welford keeps the variance of a small noise on a large mean, where the
    // sum-of-squares formula loses it to rounding.
    puara_gestures::utils::GyroCalibration cal(1000, 1.0);
    for (int i = 0; i < 1000; ++i)
    {
        const double noise = (i % 2 == 0) ? 0.5 : -0.5;
        cal.update({1.0e8 + noise, 0.0, 0.0});
    }
    REQUIRE(cal.calibrated);
    CHECK(cal.bias.x == Approx(1.0e8));
    CHECK(cal.stdDev.x == Approx(0.5).epsilon(1e-6));
}

// chrono.h
TEST_CASE("getCurrentTimeMicroseconds is monotonic", "[utils]")
{
    auto t0 = getCurrentTimeMicroseconds();
    std::this_thread::sleep_for(std::chrono::microseconds(100));
    auto t1 = getCurrentTimeMicroseconds();

    REQUIRE(t1 >= t0);
}

// circularbuffer.h
TEST_CASE("CircularBuffer retains most recent values", "[utils]")
{
    puara_gestures::utils::CircularBuffer buf;
    buf.size = 3;

    buf.add(1.0);
    buf.add(2.0);
    buf.add(3.0);
    buf.add(4.0);

    REQUIRE(buf.buffer.size() == 3);
    REQUIRE(buf.buffer[0] == Approx(4.0));
    REQUIRE(buf.buffer[1] == Approx(3.0));
    REQUIRE(buf.buffer[2] == Approx(2.0));
}

TEST_CASE("CircularBuffer resizes on the next add() after size changes", "[utils]")
{
    puara_gestures::utils::CircularBuffer<int> buf(4);
    for(int i = 1; i <= 4; i++)
        buf.add(i);
    REQUIRE(buf.buffer.size() == 4);

    // Shrinking keeps the newest values.
    buf.size = 2;
    CHECK(buf.buffer.capacity() == 4);
    buf.add(5);
    REQUIRE(buf.buffer.capacity() == 2);
    REQUIRE(buf.buffer.size() == 2);
    CHECK(buf.buffer[0] == 5);
    CHECK(buf.buffer[1] == 4);

    // Growing keeps every stored value and makes room for more.
    buf.size = 5;
    buf.add(6);
    buf.add(7);
    buf.add(8);
    REQUIRE(buf.buffer.capacity() == 5);
    REQUIRE(buf.buffer.size() == 5);
    CHECK(buf.buffer[0] == 8);
    CHECK(buf.buffer[4] == 4);

    // A capacity set on buffer directly goes back to size on the next add().
    buf.buffer.set_capacity(3);
    buf.add(9);
    CHECK(buf.buffer.capacity() == 5);
    CHECK(buf.buffer[0] == 9);
}

// discretizer.h
TEST_CASE("Discretizer detects changes in data flow", "[utils]")
{
    puara_gestures::utils::Discretizer detector;
    detector.isNew(0.0);

    REQUIRE(detector.isNew(0.0) == false);
    REQUIRE(detector.isNew(0.0) == false);
    REQUIRE(detector.isNew(1.0) == true);
    REQUIRE(detector.isNew(1.0) == false);
    REQUIRE(detector.isNew(0.0) == true);
    REQUIRE(detector.isNew(1.0) == true);

}

// leakyintegrator.h
TEST_CASE("LeakyIntegrator basic leak behavior with freq = 0", "[utils]")
{
    puara_gestures::utils::LeakyIntegrator integrator(0.0, 0.0, 0.5, 0, 0);

    REQUIRE(integrator.current_value == Approx(0.0));
    REQUIRE(integrator.old_value == Approx(0.0));

    double v1 = integrator.integrate(1.0);
    REQUIRE(v1 == Approx(1.0));
    REQUIRE(integrator.current_value == Approx(1.0));
    REQUIRE(integrator.old_value == Approx(1.0));

    double v2 = integrator.integrate(1.0);
    REQUIRE(v2 == Approx(1.5));
    REQUIRE(integrator.current_value == Approx(1.5));
    REQUIRE(integrator.old_value == Approx(1.5));

    double v3 = integrator.integrate(2.0);
    REQUIRE(v3 == Approx(2.75)); // 2.0 + 1.5*0.5
}

TEST_CASE("LeakyIntegrator cutoff branch when timer pushes update", "[utils]")
{
    puara_gestures::utils::LeakyIntegrator integrator;
    integrator.leak = 0.5;
    integrator.old_value = 0.0;

    // set a far future timer to force the 'reading + old_value' branch for freq > 0
    unsigned long long fakeTimer = ULLONG_MAX - 1000;
    double v1 = integrator.integrate(1.0, 0.0, 0.5, 100, fakeTimer);
    REQUIRE(v1 == Approx(1.0));
    REQUIRE(integrator.old_value == Approx(1.0));

    double v2 = integrator.integrate(1.0, integrator.old_value, 0.5, 100, fakeTimer);
    REQUIRE(v2 == Approx(2.0));

    // The oldValue argument is the history, whatever the member holds.
    double v3 = integrator.integrate(1.0, 5.0, 0.5, 100, fakeTimer);
    REQUIRE(v3 == Approx(6.0));
}

TEST_CASE("LeakyIntegrator takes its period from the freq argument", "[utils]")
{
    using puara_gestures::utils::getCurrentTimeMilliseconds;

    // Member frequency 1 Hz (1000 ms). The call asks for 1000 Hz (1 ms).
    puara_gestures::utils::LeakyIntegrator integrator(0.0, 0.0, 0.5, 1, 0);

    // Last leak step 500 ms ago: past the 1 ms period of the argument,
    // inside the 1000 ms period of the member, so the call must leak.
    unsigned long long timer = getCurrentTimeMilliseconds() - 500;
    REQUIRE(integrator.integrate(1.0, 2.0, 0.5, 1000, timer) == Approx(2.0)); // 1 + 2*0.5

    // A member frequency of 0 with freq > 0 used to divide by zero.
    puara_gestures::utils::LeakyIntegrator untimed(0.0, 0.0, 0.5, 0, 0);
    unsigned long long untimedTimer = 0;
    REQUIRE(untimed.integrate(1.0, 2.0, 0.5, 100, untimedTimer) == Approx(2.0));
    REQUIRE(untimedTimer > 0);
}

TEST_CASE("LeakyIntegrator advances a caller-owned timer", "[utils]")
{
    using puara_gestures::utils::getCurrentTimeMilliseconds;

    puara_gestures::utils::LeakyIntegrator integrator(0.0, 0.0, 0.5, 1, 0); // 1 Hz, 1000 ms
    unsigned long long timer = 0;

    // A full period has passed since timer = 0: leak step, and the caller's
    // timer (not the member) is stamped with the current time.
    const unsigned long long before = getCurrentTimeMilliseconds();
    REQUIRE(integrator.integrate(2.0, 0.5, timer) == Approx(2.0));
    REQUIRE(timer >= before);
    REQUIRE(timer <= getCurrentTimeMilliseconds());
    REQUIRE(integrator.timer == 0);

    // Same period: the reading accumulates without leak and the timer stays.
    const unsigned long long stamped = timer;
    REQUIRE(integrator.integrate(2.0, 0.5, timer) == Approx(4.0)); // 2 + 2
    REQUIRE(timer == stamped);

    // Last step two periods ago: leak again and stamp the timer again.
    timer = stamped - 2000;
    REQUIRE(integrator.integrate(2.0, 0.5, timer) == Approx(4.0)); // 2 + 4*0.5
    REQUIRE(timer >= stamped);
}

// maprange.h
TEST_CASE("MapRange maps and preserves values when outMin == outMax", "[utils]")
{
    puara_gestures::utils::MapRange mapper;
    mapper.inMin = 0;
    mapper.inMax = 10;
    mapper.outMin = 0;
    mapper.outMax = 100;

    REQUIRE(mapper.range(5) == Approx(50.0));
    REQUIRE(mapper.range(0) == Approx(0.0));
    REQUIRE(mapper.range(10) == Approx(100.0));

    mapper.outMin = 2;
    mapper.outMax = 2;
    REQUIRE(mapper.range(5) == Approx(2.0));
}

TEST_CASE("MapRangeImpl maps in its own type", "[utils]")
{
    // int: 10-bit ADC to 8-bit PWM. The division truncates toward outMin.
    puara_gestures::utils::MapRangeImpl<int> toPwm;
    toPwm.inMin = 0;
    toPwm.inMax = 1023;
    toPwm.outMin = 0;
    toPwm.outMax = 255;
    static_assert(std::is_same_v<decltype(toPwm.range(0)), int>);
    CHECK(toPwm.range(0) == 0);
    CHECK(toPwm.range(512) == 127); // 127.6
    CHECK(toPwm.range(1023) == 255);
    CHECK(toPwm.current_in == 1023);

    // Reversed output: 127.4 is rounded toward outMin (255), to 128.
    toPwm.outMin = 255;
    toPwm.outMax = 0;
    CHECK(toPwm.range(512) == 128);

    // MapRange computes in double and truncates toward 0, to 127.
    puara_gestures::utils::MapRange mapper;
    mapper.inMin = 0;
    mapper.inMax = 1023;
    mapper.outMin = 255;
    mapper.outMax = 0;
    CHECK(mapper.range(512) == 127);

    // float
    puara_gestures::utils::MapRangeImpl<float> unit;
    unit.inMin = 0.0f;
    unit.inMax = 10.0f;
    unit.outMin = 0.0f;
    unit.outMax = 1.0f;
    static_assert(std::is_same_v<decltype(unit.range(0.0f)), float>);
    CHECK(unit.range(2.5f) == Approx(0.25f));
    CHECK(unit.range(-5.0f) == Approx(-0.5f));

    // Small unsigned type with increasing ranges: computed in int, no overflow.
    puara_gestures::utils::MapRangeImpl<std::uint8_t> percent;
    percent.inMin = 0;
    percent.inMax = 100;
    percent.outMin = 0;
    percent.outMax = 255;
    CHECK(percent.range(50) == 127);
    CHECK(percent.range(100) == 255);

    // Same edge cases as MapRange.
    toPwm.inMin = 5;
    toPwm.inMax = 5;
    CHECK(toPwm.range(7) == 255);
    toPwm.inMax = 10;
    toPwm.outMax = 255;
    CHECK(toPwm.range(7) == 255);
}

TEST_CASE("MapRange keeps its float and int overloads", "[utils]")
{
    static_assert(
        std::is_base_of_v<puara_gestures::utils::MapRangeImpl<double>, puara_gestures::utils::MapRange>);

    puara_gestures::utils::MapRange mapper;
    mapper.inMin = 0;
    mapper.inMax = 10;
    mapper.outMin = 0;
    mapper.outMax = 1;
    static_assert(std::is_same_v<decltype(mapper.range(1)), int>);
    static_assert(std::is_same_v<decltype(mapper.range(1.0f)), float>);
    static_assert(std::is_same_v<decltype(mapper.range(1.0)), double>);
    CHECK(mapper.range(5.0) == Approx(0.5));
    CHECK(mapper.range(5.0f) == Approx(0.5f));
    CHECK(mapper.range(5) == 0);
    CHECK(mapper.current_in == Approx(5.0));
}

// rollingminmax.h
TEST_CASE("RollingMinMax tracks the min and max of a sliding window", "[utils]")
{
    puara_gestures::utils::RollingMinMax<int> window(3);

    auto range1 = window.update(10);
    REQUIRE(range1.min == Approx(10));
    REQUIRE(range1.max == Approx(10));

    auto range2 = window.update(4);
    REQUIRE(range2.min == Approx(4));
    REQUIRE(range2.max == Approx(10));

    auto range3 = window.update(7);
    REQUIRE(range3.min == Approx(4));
    REQUIRE(range3.max == Approx(10));

    auto range4 = window.update(2);
    REQUIRE(range4.min == Approx(2));
    REQUIRE(range4.max == Approx(7));

    auto range5 = window.update(12);
    REQUIRE(range5.min == Approx(2));
    REQUIRE(range5.max == Approx(12));
}

TEST_CASE("RollingMinMax drops values that leave the window", "[utils]")
{
    puara_gestures::utils::RollingMinMax<double> window(2);
    CHECK(window.current_value.min == 0.0);
    CHECK(window.current_value.max == 0.0);

    window.update(-5.0);
    window.update(3.0);
    CHECK(window.current_value.min == -5.0);
    CHECK(window.current_value.max == 3.0);

    // -5 leaves the window of 2.
    auto range = window.update(1.0);
    CHECK(range.min == 1.0);
    CHECK(range.max == 3.0);
    CHECK(window.current_value.min == 1.0);
    CHECK(window.current_value.max == 3.0);
}

TEST_CASE("RollingMinMax with a window of 0 returns the latest value", "[utils]")
{
    puara_gestures::utils::RollingMinMax<int> window(0);
    auto range = window.update(7);
    CHECK(range.min == 7);
    CHECK(range.max == 7);
    range = window.update(-2);
    CHECK(range.min == -2);
    CHECK(range.max == -2);
}



//threshold.h
TEST_CASE("Threshold clamps values to the specified range", "[utils]")
{
    puara_gestures::utils::Threshold thresh{-1.0, 1.0};
    double safe = thresh.update(1.5);
    double raw  = thresh.current;

    REQUIRE(safe == Approx(1.0));
    REQUIRE(raw == Approx(1.5));

    REQUIRE(thresh.update(-2.0) == Approx(-1.0));
    REQUIRE(thresh.update(0.5) == Approx(0.5));
    REQUIRE(thresh.update(-0.5) == Approx(-0.5));
}



// wrap.h
TEST_CASE("Wrap keeps values inside the interval and wraps values above and below", "[utils][wrap]")
{
    Wrap w;
    w.min = -M_PI;
    w.max = M_PI;

    REQUIRE(w.wrap(0.0) == Approx(0.0));
    REQUIRE(w.wrap(M_PI) == Approx(-M_PI));
    REQUIRE(w.wrap(-M_PI) == Approx(-M_PI));

    REQUIRE(w.wrap(M_PI + 0.1) == Approx(-M_PI + 0.1));
    REQUIRE(w.wrap(3.0 * M_PI + 0.2) == Approx(-M_PI + 0.2));
    REQUIRE(w.wrap(-M_PI - 0.1) == Approx(M_PI - 0.1));
}

TEST_CASE("Wrap works for a nonzero interval", "[utils][wrap]")
{
    Wrap w;
    w.min = 10.0;
    w.max = 20.0;

    REQUIRE(w.wrap(10.0) == Approx(10.0));
    REQUIRE(w.wrap(15.0) == Approx(15.0));
    REQUIRE(w.wrap(20.0) == Approx(10.0));

    REQUIRE(w.wrap(21.0) == Approx(11.0));
    REQUIRE(w.wrap(29.0) == Approx(19.0));
    REQUIRE(w.wrap(30.0) == Approx(10.0));

    REQUIRE(w.wrap(9.0) == Approx(19.0));
}

TEST_CASE("Unwrap continues increasing through the positive boundary", "[utils][unwrap]")
{
    Unwrap u(-M_PI, M_PI);

    double first = u.unwrap(M_PI - 0.1);
    REQUIRE(first == Approx(M_PI - 0.1));

    double second = u.unwrap(-M_PI + 0.1);
    REQUIRE(second == Approx(M_PI + 0.1));

    double third = u.unwrap(-M_PI + 0.2);
    REQUIRE(third == Approx(M_PI + 0.2));

    double fourth = u.unwrap(-M_PI + 0.3);
    REQUIRE(fourth == Approx(M_PI + 0.3));
}

TEST_CASE("Unwrap continues decreasing through the negative boundary and resets cleanly", "[utils][unwrap]")
{
    Unwrap u(-M_PI, M_PI);

    double first = u.unwrap(-M_PI + 0.1);
    REQUIRE(first == Approx(-M_PI + 0.1));

    double second = u.unwrap(M_PI - 0.1);
    REQUIRE(second == Approx(-M_PI - 0.1));

    double third = u.unwrap(M_PI - 0.2);
    REQUIRE(third == Approx(-M_PI - 0.2));

    u.clear();
    double restart = u.unwrap(1.0);
    REQUIRE(restart == Approx(1.0));
}

TEST_CASE("OneEuro passes the first sample through unchanged", "[utils][oneeuro]")
{
    OneEuro filter;
    REQUIRE(filter.filter(5.0, 0.01) == Approx(5.0));
    REQUIRE(filter.current_value == Approx(5.0));
}

TEST_CASE("OneEuro holds steady on a constant signal", "[utils][oneeuro]")
{
    OneEuro filter{1.0, 0.0};
    filter.filter(3.0, 0.01);
    for(int i = 0; i < 50; ++i)
    {
        filter.filter(3.0, 0.01);
    }
    REQUIRE(filter.current_value == Approx(3.0).margin(1e-6));
}

TEST_CASE("OneEuro smooths a step response monotonically toward the target",
          "[utils][oneeuro]")
{
    OneEuro filter{1.0, 0.0};  // low cutoff, no speed adaptation
    filter.filter(0.0, 0.01);  // settle at 0

    double prev = filter.current_value;
    // Feed a step to 1.0; the output should climb gradually, staying in (0, 1).
    for(int i = 0; i < 5; ++i)
    {
        double out = filter.filter(1.0, 0.01);
        REQUIRE(out > prev);       // moving toward the target
        REQUIRE(out > 0.0);
        REQUIRE(out < 1.0);        // lagging, not jumping
        prev = out;
    }

    // Given enough samples it approaches the target.
    for(int i = 0; i < 500; ++i)
    {
        filter.filter(1.0, 0.01);
    }
    REQUIRE(filter.current_value == Approx(1.0).margin(0.01));
}

TEST_CASE("OneEuro rejects jitter more than it delays fast motion", "[utils][oneeuro]")
{
    // Jitter around a constant: filtered output should sit near the mean.
    OneEuro still{1.0, 0.0};
    still.filter(0.0, 0.01);
    double sign = 1.0;
    double maxDeviation = 0.0;
    for(int i = 0; i < 200; ++i)
    {
        still.filter(sign * 1.0, 0.01);  // raw swings +/-1
        sign = -sign;
        maxDeviation = std::max(maxDeviation, std::fabs(still.current_value));
    }
    REQUIRE(maxDeviation < 0.5);  // heavily attenuated vs the +/-1 raw jitter

    // With speed adaptation on, a sustained fast ramp is tracked closely.
    OneEuro fast{1.0, 1.0};
    double value = 0.0;
    fast.filter(value, 0.01);
    for(int i = 0; i < 100; ++i)
    {
        value += 1.0;  // fast, steady ramp
        fast.filter(value, 0.01);
    }
    REQUIRE(fast.current_value == Approx(value).margin(2.0));
}

TEST_CASE("SchmittTrigger switches with hysteresis and reports edges", "[utils][schmitt]")
{
    SchmittTrigger gate{0.3, 0.7};  // low, high

    // Starts OFF; a value between the thresholds does not switch it on.
    REQUIRE(gate.update(0.5) == false);
    REQUIRE(gate.rose == false);
    REQUIRE(gate.fell == false);

    // Rising to `high` switches ON and flags the rising edge once.
    REQUIRE(gate.update(0.8) == true);
    REQUIRE(gate.rose == true);
    REQUIRE(gate.fell == false);

    // Back in the hysteresis band: stays ON, no edge.
    REQUIRE(gate.update(0.5) == true);
    REQUIRE(gate.rose == false);
    REQUIRE(gate.fell == false);

    // Falling to `low` switches OFF and flags the falling edge once.
    REQUIRE(gate.update(0.2) == false);
    REQUIRE(gate.fell == true);
    REQUIRE(gate.rose == false);

    // In the band again: stays OFF.
    REQUIRE(gate.update(0.5) == false);
    REQUIRE(gate.rose == false);
    REQUIRE(gate.fell == false);
}

TEST_CASE("SchmittTrigger rejects chatter around a single level", "[utils][schmitt]")
{
    SchmittTrigger gate{0.4, 0.6};
    gate.update(0.7);  // ON

    // Jitter within the hysteresis band must not toggle the state.
    int transitions = 0;
    double jitter[] = {0.55, 0.45, 0.58, 0.42, 0.5, 0.59, 0.41};
    for(double v : jitter)
    {
        gate.update(v);
        if(gate.rose || gate.fell)
        {
            transitions++;
        }
    }
    REQUIRE(transitions == 0);
    REQUIRE(gate.state == true);
}

TEST_CASE("PeakDetector finds peaks and troughs as the signal turns", "[utils][peak]")
{
    PeakDetector detector;  // delta 0

    // Rising then falling: the top is a peak.
    detector.update(0.0);
    detector.update(1.0);
    detector.update(2.0);   // running max
    bool atPeak = detector.update(1.5);  // turned down -> peak at 2.0
    REQUIRE(atPeak == true);
    REQUIRE(detector.peak == true);
    REQUIRE(detector.peakValue == Approx(2.0));

    // Continue down then up: the bottom is a trough.
    detector.update(0.5);
    detector.update(0.0);   // running min
    detector.update(0.8);   // turned up -> trough at 0.0
    REQUIRE(detector.trough == true);
    REQUIRE(detector.troughValue == Approx(0.0));
}

TEST_CASE("PeakDetector delta rejects small wiggles", "[utils][peak]")
{
    PeakDetector detector{1.0};  // require a swing of 1.0

    detector.update(0.0);
    detector.update(5.0);   // rising, running max 5.0

    // A tiny dip (< delta) must not be reported as a peak.
    detector.update(4.5);
    REQUIRE(detector.peak == false);

    // Resume rising: still no peak, the max just extends.
    detector.update(6.0);
    REQUIRE(detector.peak == false);

    // A real drop past delta from the max confirms the peak at 6.0.
    detector.update(4.0);
    REQUIRE(detector.peak == true);
    REQUIRE(detector.peakValue == Approx(6.0));
}

TEST_CASE("Normalizer auto-ranges a signal to 0..1", "[utils][normalizer]")
{
    Normalizer norm;  // outputs 0..1, expand-only

    // First sample seeds the range and maps to outMin.
    REQUIRE(norm.update(5.0) == Approx(0.0));

    // A larger value becomes the new max -> maps to 1.0.
    REQUIRE(norm.update(10.0) == Approx(1.0));
    REQUIRE(norm.max == Approx(10.0));

    // A smaller value becomes the new min -> maps to 0.0.
    REQUIRE(norm.update(0.0) == Approx(0.0));
    REQUIRE(norm.min == Approx(0.0));

    // Now the range is [0, 10]: the midpoint maps to 0.5.
    REQUIRE(norm.update(5.0) == Approx(0.5));
}

TEST_CASE("Normalizer honours a custom output range", "[utils][normalizer]")
{
    Normalizer norm{-1.0, 1.0};

    norm.update(0.0);    // seed min
    norm.update(100.0);  // seed max -> maps to outMax
    REQUIRE(norm.current_value == Approx(1.0));

    // Midpoint of [0,100] maps to the middle of [-1, 1] = 0.
    REQUIRE(norm.update(50.0) == Approx(0.0));
    // Bottom maps to outMin.
    REQUIRE(norm.update(0.0) == Approx(-1.0));
}

TEST_CASE("Normalizer freezes the range when not calibrating", "[utils][normalizer]")
{
    Normalizer norm;
    norm.update(0.0);
    norm.update(10.0);  // range [0, 10]

    norm.calibrating = false;

    // A value beyond the frozen range is clamped, not learned.
    REQUIRE(norm.update(20.0) == Approx(1.0));
    REQUIRE(norm.max == Approx(10.0));  // range unchanged
}

TEST_CASE("OneEuro clock-based filter passes the first sample and lags the next",
          "[utils][oneeuro]")
{
    // The elapsed time comes from the clock, so the test checks a bound that
    // holds for any positive time step (the second output lies strictly
    // between the two samples).
    OneEuro filter{1.0, 0.0};
    REQUIRE(filter.filter(2.0) == Approx(2.0));
    double out = filter.filter(3.0);
    REQUIRE(out > 2.0);
    REQUIRE(out < 3.0);
    REQUIRE(filter.current_value == Approx(out));
}

TEST_CASE("OneEuro replaces a zero or negative time step with one microsecond",
          "[utils][oneeuro]")
{
    // With beta = 0 the cutoff is mincutoff, so one step of 1e-6 s moves the
    // output by alpha = 1 / (1 + tau / 1e-6) of the way to the input.
    const double tau = 1.0 / (2.0 * M_PI * 1.0);
    const double alpha = 1.0 / (1.0 + tau / 1e-6);

    OneEuro zero{1.0, 0.0};
    zero.filter(0.0, 0.01);
    REQUIRE(zero.filter(1.0, 0.0) == Approx(alpha).epsilon(1e-9));

    OneEuro negative{1.0, 0.0};
    negative.filter(0.0, 0.01);
    REQUIRE(negative.filter(1.0, -0.5) == Approx(alpha).epsilon(1e-9));
}

TEST_CASE("OneEuro reset() behaves like a fresh filter", "[utils][oneeuro]")
{
    OneEuro used{2.0, 0.5, 1.5};
    used.filter(0.0, 0.01);
    used.filter(10.0, 0.01);
    REQUIRE(used.current_value > 0.0);

    used.reset();
    REQUIRE(used.current_value == Approx(0.0).margin(1e-12));
    REQUIRE(used.beta == Approx(0.5));  // configuration kept

    // Without the reset the first sample would be smoothed against the old
    // state. On a new filter it passes through unchanged.
    OneEuro fresh{2.0, 0.5, 1.5};
    const double values[] = {5.0, 6.0, 4.0, 4.5};
    for(double v : values)
    {
        REQUIRE(used.filter(v, 0.02) == Approx(fresh.filter(v, 0.02)).margin(1e-12));
    }
}

TEST_CASE("SchmittTrigger current_value() and reset()", "[utils][schmitt]")
{
    SchmittTrigger used{0.3, 0.7};
    used.update(0.9);
    REQUIRE(used.current_value() == true);
    REQUIRE(used.rose == true);

    used.reset();
    REQUIRE(used.current_value() == false);
    REQUIRE(used.rose == false);
    REQUIRE(used.fell == false);
    REQUIRE(used.low == Approx(0.3));  // configuration kept
    REQUIRE(used.high == Approx(0.7));

    // Without the reset a value in the band would keep the gate on.
    SchmittTrigger fresh{0.3, 0.7};
    const double values[] = {0.5, 0.8, 0.5, 0.1};
    for(double v : values)
    {
        REQUIRE(used.update(v) == fresh.update(v));
        REQUIRE(used.rose == fresh.rose);
        REQUIRE(used.fell == fresh.fell);
    }
    REQUIRE(used.fell == true);
}

TEST_CASE("PeakDetector reports a peak when the signal first moves down",
          "[utils][peak]")
{
    PeakDetector detector{1.0};
    detector.update(5.0);  // no direction yet

    // A dip smaller than delta leaves the direction undecided.
    REQUIRE(detector.update(4.5) == false);

    // Falling more than delta below the start marks the start as a peak.
    REQUIRE(detector.update(3.5) == true);
    REQUIRE(detector.peak == true);
    REQUIRE(detector.trough == false);
    REQUIRE(detector.peakValue == Approx(5.0));
    REQUIRE(detector.current_value() == Approx(5.0));

    // Then it looks for a trough at the running minimum.
    detector.update(3.0);
    REQUIRE(detector.update(4.5) == true);
    REQUIRE(detector.trough == true);
    REQUIRE(detector.troughValue == Approx(3.0));
}

TEST_CASE("PeakDetector reset() behaves like a fresh detector", "[utils][peak]")
{
    PeakDetector used{0.5};
    used.update(0.0);
    used.update(2.0);
    used.update(1.0);  // peak at 2, now looking for a trough
    REQUIRE(used.peakValue == Approx(2.0));

    used.reset();
    REQUIRE(used.peak == false);
    REQUIRE(used.trough == false);
    REQUIRE(used.peakValue == Approx(0.0).margin(1e-12));
    REQUIRE(used.troughValue == Approx(0.0).margin(1e-12));
    REQUIRE(used.current_value() == Approx(0.0).margin(1e-12));
    REQUIRE(used.delta == Approx(0.5));  // configuration kept

    // Without the reset the first rise would be read as a trough at 1.
    PeakDetector fresh{0.5};
    const double values[] = {3.0, 4.0, 3.2, 3.0, 3.8};
    for(double v : values)
    {
        REQUIRE(used.update(v) == fresh.update(v));
        REQUIRE(used.peak == fresh.peak);
        REQUIRE(used.trough == fresh.trough);
        REQUIRE(used.peakValue == Approx(fresh.peakValue));
        REQUIRE(used.troughValue == Approx(fresh.troughValue));
    }
    REQUIRE(used.peakValue == Approx(4.0));
    REQUIRE(used.troughValue == Approx(3.0));
}

TEST_CASE("Normalizer decay relaxes the learned range toward the input",
          "[utils][normalizer]")
{
    Normalizer norm;
    norm.decay = 0.5;

    REQUIRE(norm.update(0.0) == Approx(0.0));

    // The max expands to 10, then both ends move halfway to 10 (range [5, 10]).
    REQUIRE(norm.update(10.0) == Approx(1.0));
    REQUIRE(norm.min == Approx(5.0));
    REQUIRE(norm.max == Approx(10.0));

    // Both ends move halfway to 6 (range [5.5, 8]), and 6 maps to 0.2.
    REQUIRE(norm.update(6.0) == Approx(0.2));
    REQUIRE(norm.min == Approx(5.5));
    REQUIRE(norm.max == Approx(8.0));
}

TEST_CASE("Normalizer maps a degenerate range to outMin and clamps below it",
          "[utils][normalizer]")
{
    // A constant input has no range, so the output stays at outMin.
    Normalizer flat{-1.0, 1.0};
    REQUIRE(flat.update(3.0) == Approx(-1.0));
    REQUIRE(flat.update(3.0) == Approx(-1.0));
    REQUIRE(flat.min == Approx(flat.max));

    // A value below a frozen range is clamped to outMin.
    Normalizer frozen;
    frozen.update(0.0);
    frozen.update(10.0);
    frozen.calibrating = false;
    REQUIRE(frozen.update(-5.0) == Approx(0.0));
    REQUIRE(frozen.min == Approx(0.0));
}

TEST_CASE("Normalizer reset() forgets the learned range", "[utils][normalizer]")
{
    Normalizer used;
    used.update(0.0);
    used.update(10.0);
    used.update(5.0);
    REQUIRE(used.current_value == Approx(0.5));

    used.reset();
    REQUIRE(used.min == Approx(0.0).margin(1e-12));
    REQUIRE(used.max == Approx(0.0).margin(1e-12));
    REQUIRE(used.current_value == Approx(0.0).margin(1e-12));

    // Without the reset the first sample would map against [0, 10].
    Normalizer fresh;
    const double values[] = {20.0, 30.0, 25.0};
    for(double v : values)
    {
        REQUIRE(used.update(v) == Approx(fresh.update(v)));
        REQUIRE(used.min == Approx(fresh.min));
        REQUIRE(used.max == Approx(fresh.max));
    }
    REQUIRE(used.current_value == Approx(0.5));

    // With a custom range the first sample after a reset maps to outMin, as
    // on a new object.
    Normalizer ranged{-1.0, 1.0};
    ranged.update(0.0);
    ranged.update(4.0);
    ranged.reset();
    REQUIRE(ranged.update(7.0) == Approx(-1.0));
    REQUIRE(ranged.update(9.0) == Approx(1.0));
}

TEST_CASE("Normalizer starts at outMin, as after reset()", "[utils][normalizer]")
{
    Normalizer fresh(-1.0, 1.0);
    REQUIRE(fresh.current_value == Approx(-1.0));

    Normalizer used(-1.0, 1.0);
    used.update(3.0);
    used.update(7.0);
    used.reset();
    REQUIRE(used.current_value == Approx(fresh.current_value));
}

// smooth.h
TEST_CASE("Smooth averages the last size values", "[utils]")
{
    puara_gestures::utils::Smooth smoother(3);
    CHECK(smoother.smooth(3.0) == Approx(3.0));
    CHECK(smoother.smooth(6.0) == Approx(4.5));
    CHECK(smoother.smooth(9.0) == Approx(6.0));
    // 3 leaves the window of 3.
    CHECK(smoother.smooth(12.0) == Approx(9.0));
    CHECK(smoother.list.size() == 3);
    CHECK(smoother.list.front() == 12.0);
    CHECK(smoother.list.back() == 6.0);

    smoother.clear();
    CHECK(smoother.list.empty());
    CHECK(smoother.smooth(1.0) == Approx(1.0));
}

TEST_CASE("Smooth applies a change of size on the next reading", "[utils]")
{
    puara_gestures::utils::Smooth smoother(4);
    for (double v : {1.0, 2.0, 3.0, 4.0})
        smoother.smooth(v);

    // A smaller size keeps the newest values (4, 3 and 2), and 5 then pushes 2 out.
    smoother.size = 3;
    CHECK(smoother.smooth(5.0) == Approx(4.0));
    CHECK(smoother.list.capacity() == 3);

    smoother.size = 5;
    CHECK(smoother.smooth(6.0) == Approx(4.5));
    CHECK(smoother.list.size() == 4);
}

TEST_CASE("Smooth with a size of 0 keeps nothing and returns 0", "[utils]")
{
    puara_gestures::utils::Smooth smoother(0);
    CHECK(smoother.smooth(5.0) == 0.0);
    CHECK(smoother.list.empty());
}

// numpad.h

TEST_CASE("Numpad returns the eight directions and neutral", "[utils][numpad]")
{
    const double d = 0.7071;
    const struct { double x, up; int expected; } positions[] = {
        {0, 0, 5}, {1, 0, 6}, {d, d, 9}, {0, 1, 8}, {-d, d, 7},
        {-1, 0, 4}, {-d, -d, 1}, {0, -1, 2}, {d, -d, 3}, {0.4, 0.2, 5}};

    for(const auto& p : positions)
    {
        INFO(p.x << " " << p.up);
        // Negative Y is up by default.
        REQUIRE(Numpad().update(p.x, -p.up) == p.expected);

        Numpad upright;
        upright.invertY = false;
        REQUIRE(upright.update(p.x, p.up) == p.expected);

        Numpad mirrored;
        mirrored.mirror = true;
        REQUIRE(mirrored.update(-p.x, -p.up) == p.expected);
    }
}

TEST_CASE("Numpad reads four buttons", "[utils][numpad]")
{
    Numpad pad;
    REQUIRE(pad.update(false, false, false, false) == 5);
    REQUIRE(pad.update(true, false, false, false) == 8);
    REQUIRE(pad.update(true, false, false, true) == 9);
    REQUIRE(pad.update(false, false, false, true) == 6);
    REQUIRE(pad.update(false, true, false, true) == 3);
    REQUIRE(pad.update(false, true, false, false) == 2);
    REQUIRE(pad.update(false, true, true, false) == 1);
    REQUIRE(pad.update(false, false, true, false) == 4);
    REQUIRE(pad.update(true, false, true, false) == 7);
    // Opposite buttons cancel each other.
    REQUIRE(pad.update(true, true, true, true) == 5);
    REQUIRE(pad.update(true, true, false, true) == 6);

    pad.mirror = true;
    REQUIRE(pad.update(true, false, true, false) == 9);
    REQUIRE(pad.update(false, true, false, false) == 2);
    pad.invertY = false;
    REQUIRE(pad.update(false, true, false, false) == 2);
}

TEST_CASE("Numpad holds its direction inside the hysteresis margin", "[utils][numpad]")
{
    const auto at = [](Numpad& pad, double degrees) {
        const double angle = degrees * M_PI / 180.0;
        return pad.update(std::cos(angle), -std::sin(angle));
    };

    // The edge between 6 and 9 is at 22.5 degrees, and the margin is 10.
    Numpad pad;
    REQUIRE(at(pad, 0) == 6);
    REQUIRE(at(pad, 32) == 6);
    REQUIRE(at(pad, 33) == 9);
    REQUIRE(at(pad, 13) == 9);
    REQUIRE(at(pad, 12) == 6);
    // The margin also works across 180 degrees.
    REQUIRE(at(pad, 180) == 4);
    REQUIRE(at(pad, -149) == 4);
    REQUIRE(at(pad, -147) == 1);

    // No margin when the stick comes from neutral.
    REQUIRE(pad.update(0.0, 0.0) == 5);
    REQUIRE(at(pad, 23) == 9);

    Numpad plain;
    plain.hysteresisDeg = 0.0;
    REQUIRE(at(plain, 0) == 6);
    REQUIRE(at(plain, 23) == 9);
    REQUIRE(at(plain, 22) == 6);
}

TEST_CASE("Numpad does not flicker at the edge of the dead zone", "[utils][numpad]")
{
    // A stick that rests at the edge, with a little sensor noise.
    Numpad pad;
    int changes = 0;
    for(int i = 0; i < 1000; ++i)
    {
        pad.update(0.5 + (i % 2 == 0 ? 0.01 : -0.01), 0.0);
        changes += pad.changed;
    }
    REQUIRE(pad.value == 6);
    REQUIRE(changes == 1);

    REQUIRE(pad.update(0.41, 0.0) == 6);
    REQUIRE(pad.update(0.39, 0.0) == 5);
    // From neutral, the stick has to reach the dead zone again.
    REQUIRE(pad.update(0.49, 0.0) == 5);
    REQUIRE(pad.update(0.5, 0.0) == 6);

    pad.hysteresisRatio = 0.0;
    REQUIRE(pad.update(0.49, 0.0) == 5);

    // The margin follows the unit of the stick and the size of the dead zone.
    for(double deadzone : {0.05, 200.0})
    {
        Numpad scaled;
        scaled.deadzone = deadzone;
        REQUIRE(scaled.update(deadzone * 1.01, 0.0) == 6);
        REQUIRE(scaled.update(deadzone * 0.81, 0.0) == 6);
        REQUIRE(scaled.update(deadzone * 0.79, 0.0) == 5);
    }
}

TEST_CASE("Numpad reports changes, and handles its limits", "[utils][numpad]")
{
    Numpad pad;
    pad.update(0.0, 0.0);
    REQUIRE(pad.changed);
    pad.update(0.1, 0.0);
    REQUIRE_FALSE(pad.changed);
    pad.update(1.0, 0.0);
    REQUIRE(pad.changed);
    REQUIRE(pad.value == 6);
    pad.update(1.0, 0.0);
    REQUIRE_FALSE(pad.changed);

    pad.reset();
    REQUIRE(pad.value == 5);
    REQUIRE_FALSE(pad.changed);

    REQUIRE(pad.update(std::nan(""), 1.0) == 5);
    pad.deadzone = 0.0;
    REQUIRE(pad.update(0.0, 0.0) == 5);
    REQUIRE(pad.update(0.01, 0.0) == 6);
}

// zones.h

TEST_CASE("Zones divides a range into zones of the same width", "[utils][zones]")
{
    const struct { double signal; int expected; } values[] = {
        {-5.0, 0}, {0.0, 0}, {0.24, 0}, {0.25, 1}, {0.49, 1},
        {0.5, 2}, {0.75, 3}, {1.0, 3}, {7.0, 3}};
    for(const auto& v : values)
    {
        CAPTURE(v.signal);
        puara_gestures::utils::Zones zones(0.0, 1.0, 4);
        CHECK(zones.value == -1);
        CHECK(zones.update(v.signal) == v.expected);
        CHECK(zones.value == v.expected);
        CHECK(zones.changed);
    }

    // From -10 (zone 2) to 20 (zone 0).
    puara_gestures::utils::Zones reversed(20.0, -10.0, 3);
    CHECK(reversed.update(19.0) == 0);
    CHECK(reversed.update(5.0) == 1);
    CHECK(reversed.update(-9.0) == 2);
}

TEST_CASE("Zones does not flicker at an edge", "[utils][zones]")
{
    puara_gestures::utils::Zones zones(0.0, 1.0, 4);
    zones.update(0.24);
    int changes = 0;
    for(int i = 0; i < 100; ++i)
    {
        zones.update(i % 2 ? 0.23 : 0.27);
        changes += zones.changed;
    }
    CHECK(changes == 0);

    // The margin is a fifth of a zone (0.05) on both sides of the edge.
    CHECK(zones.update(0.29) == 0);
    CHECK(zones.update(0.31) == 1);
    CHECK(zones.changed);
    CHECK(zones.update(0.31) == 1);
    CHECK_FALSE(zones.changed);
    CHECK(zones.update(0.21) == 1);
    CHECK(zones.update(0.19) == 0);

    // A fast move skips zones, and arrives even without the margin.
    CHECK(zones.update(0.76) == 3);
    CHECK(zones.update(0.24) == 0);

    zones.hysteresisRatio = 0.0;
    CHECK(zones.update(0.25) == 1);
    CHECK(zones.update(0.24) == 0);
}

TEST_CASE("Zones survives odd values", "[utils][zones]")
{
    puara_gestures::utils::Zones zones(0.0, 1.0, 4);
    CHECK(zones.update(std::nan("")) == -1);
    CHECK_FALSE(zones.changed);
    zones.update(0.9);
    CHECK(zones.update(std::nan("")) == 3);
    CHECK_FALSE(zones.changed);

    // Fewer zones than the current one.
    zones.count = 2;
    CHECK(zones.update(0.9) == 1);
    CHECK(zones.changed);
    zones.count = 0;
    CHECK(zones.update(0.9) == 0);
    CHECK(zones.update(0.1) == 0);

    zones.reset();
    CHECK(zones.value == -1);
    CHECK(zones.count == 0);
    CHECK_FALSE(zones.changed);
}
