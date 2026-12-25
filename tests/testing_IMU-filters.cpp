#include <catch2/catch_all.hpp>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <puara/utils.h>
#include <thread>
#include <chrono>

using namespace Catch;

static puara_gestures::Imu9Axis makeStaticImu() {
    return puara_gestures::Imu9Axis{
        {0.0, 0.0, 9.81},   // accel x/y/z
        {1.0, 2.0, 3.0},     // gyro x/y/z
        {0.3, 0.0, 0.5}      // mag x/y/z
    };
}

static bool isQuaternionNormalized(const puara_gestures::Quaternion& q) {
    const double norm = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    return std::abs(norm - 1.0) < 1e-6;
}

TEST_CASE("Madgwick filter updates and produces a normalized quaternion", "[imu-filters]") {
    auto imu = makeStaticImu();
    puara_gestures::MadgwickQuaternionFilter filter(0.1);

    REQUIRE(filter.update(imu, true) == false);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    REQUIRE(filter.update(imu, true) == true);

    const auto& q = filter.getQuaternion();
    REQUIRE(isQuaternionNormalized(q));
}

TEST_CASE("Mahony filter updates and produces a normalized quaternion", "[imu-filters]") {
    auto imu = makeStaticImu();
    puara_gestures::MahonyQuaternionFilter filter(1.0, 0.0);

    REQUIRE(filter.update(imu, true) == false);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    REQUIRE(filter.update(imu, true) == true);

    const auto& q = filter.getQuaternion();
    REQUIRE(isQuaternionNormalized(q));
}

TEST_CASE("Kalman filter updates and produces a normalized quaternion", "[imu-filters]") {
    auto imu = makeStaticImu();
    puara_gestures::KalmanQuaternionFilter filter(0.001, 0.01);

    REQUIRE(filter.update(imu, true) == false);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    REQUIRE(filter.update(imu, true) == true);

    const auto& q = filter.getQuaternion();
    REQUIRE(isQuaternionNormalized(q));
}

TEST_CASE("IMU filters support synthetic timestamp updates", "[imu-filters]") {
    auto imu = makeStaticImu();

    {
        puara_gestures::MadgwickQuaternionFilter filter(0.1);
        REQUIRE(filter.updateWithTimestamp(imu, 0, true) == false);
        REQUIRE(filter.updateWithTimestamp(imu, 1000, true) == false);
        REQUIRE(filter.updateWithTimestamp(imu, 1500, true) == true);
        REQUIRE(isQuaternionNormalized(filter.getQuaternion()));
    }

    {
        puara_gestures::MahonyQuaternionFilter filter(1.0, 0.0);
        REQUIRE(filter.updateWithTimestamp(imu, 0, true) == false);
        REQUIRE(filter.updateWithTimestamp(imu, 1000, true) == false);
        REQUIRE(filter.updateWithTimestamp(imu, 1500, true) == true);
        REQUIRE(isQuaternionNormalized(filter.getQuaternion()));
    }

    {
        puara_gestures::KalmanQuaternionFilter filter(0.001, 0.01);
        REQUIRE(filter.updateWithTimestamp(imu, 0, true) == false);
        REQUIRE(filter.updateWithTimestamp(imu, 1000, true) == false);
        REQUIRE(filter.updateWithTimestamp(imu, 1500, true) == true);
        REQUIRE(isQuaternionNormalized(filter.getQuaternion()));
    }
}

namespace {

// The vector `v` of the room, seen by a device in the orientation `q`.
puara_gestures::Coord3D seenByDevice(const puara_gestures::Quaternion& q, const puara_gestures::Coord3D& v) {
    using namespace puara_gestures::rotation_math;
    return rotate(conjugate(q), v);
}

// Degrees between two orientations.
double degreesBetween(const puara_gestures::Quaternion& a, const puara_gestures::Quaternion& b) {
    const double dot = std::abs(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z);
    return 2.0 * std::acos(std::min(1.0, dot)) * 180.0 / 3.14159265358979323846;
}

// Largest error of a filter that starts in the orientation `truth` and reads
// perfect data from a device that does not move.
template <typename Filter>
double restingError(Filter filter, const puara_gestures::Quaternion& truth) {
    puara_gestures::Imu9Axis imu{};
    imu.accl = seenByDevice(truth, {0.0, 0.0, 1.0});
    // A magnetic field that points 70 degrees below the horizon, as in Montreal.
    imu.magn = seenByDevice(truth, {0.342, 0.0, -0.940});

    filter.quaternion = truth;
    double worst = 0.0;
    for (int i = 1; i <= 6000; i++) {
        filter.updateWithTimestamp(imu, static_cast<uint64_t>(i) * 10000, false);
        worst = std::max(worst, degreesBetween(filter.getQuaternion(), truth));
    }
    return worst;
}

} // namespace

TEST_CASE("The filters keep the orientation of a resting device", "[imu-filters]") {
    // Turned only, tilted only, then tilted and turned.
    const puara_gestures::Quaternion poses[] = {
        {0.7071068, 0.0, 0.0, 0.7071068},
        {0.9238795, 0.3826834, 0.0, 0.0},
        {0.6532815, 0.2705981, 0.2705981, 0.6532815},
        {0.8001031, 0.4619398, 0.1913417, 0.3314136},
        {0.5, 0.5, -0.5, 0.5},
    };
    for (const auto& pose : poses) {
        CAPTURE(pose.w, pose.x, pose.y, pose.z);
        CHECK(restingError(puara_gestures::MadgwickQuaternionFilter(0.1), pose) < 0.5);
        CHECK(restingError(puara_gestures::MahonyQuaternionFilter(1.0), pose) < 0.5);
        CHECK(restingError(puara_gestures::KalmanQuaternionFilter(), pose) < 0.5);
    }
}

namespace {

// Lets a filter that starts at the identity settle on a device that rests in
// the orientation `truth` for two minutes.
template <typename Filter>
void settle(Filter& filter, const puara_gestures::Quaternion& truth, bool magnetometer) {
    puara_gestures::Imu9Axis imu{};
    imu.accl = seenByDevice(truth, {0.0, 0.0, 9.81});
    if (magnetometer) {
        imu.magn = seenByDevice(truth, {0.342, 0.0, -0.940});
    }
    for (int i = 0; i < 12000; i++) {
        filter.updateWithPeriod(imu, 0.01);
    }
}

// Degrees between the direction of up of the filter and the real one.
double tiltError(const puara_gestures::OrientationFilter& filter, const puara_gestures::Quaternion& truth) {
    using namespace puara_gestures::rotation_math;
    const auto up = seenByDevice(truth, {0.0, 0.0, 1.0});
    return std::acos(std::min(1.0, dot(filter.up(), up))) / deg;
}

} // namespace

TEST_CASE("The filters find the orientation, or the tilt without a magnetometer", "[imu-filters]") {
    using namespace puara_gestures;
    const Quaternion truth{0.8001031, 0.4619398, 0.1913417, 0.3314136};

    MadgwickQuaternionFilter madgwick(0.1);
    MahonyQuaternionFilter mahony(1.0, 0.1);
    KalmanQuaternionFilter kalman;
    for (OrientationFilter* filter : std::initializer_list<OrientationFilter*>{&madgwick, &mahony, &kalman}) {
        settle(*filter, truth, true);
        CHECK(degreesBetween(filter->getQuaternion(), truth) < 0.5);

        filter->reset();
        settle(*filter, truth, false);
        CHECK(tiltError(*filter, truth) < 0.5);
    }
}

TEST_CASE("startFrom() sets the orientation from one sample", "[imu-filters]") {
    using namespace puara_gestures;
    // The last pose is upside down.
    for (const Quaternion& truth : {Quaternion{0.8001031, 0.4619398, 0.1913417, 0.3314136}, Quaternion{0.0, 0.0, 1.0, 0.0}}) {
        Imu9Axis imu{};
        imu.accl = seenByDevice(truth, {0.0, 0.0, 9.81});
        MahonyQuaternionFilter filter;
        CHECK(filter.startFrom(imu));
        CHECK(tiltError(filter, truth) < 0.05);

        imu.magn = seenByDevice(truth, {0.342, 0.0, -0.940});
        CHECK(filter.startFrom(imu));
        CHECK(degreesBetween(filter.getQuaternion(), truth) < 0.05);
    }
    KalmanQuaternionFilter filter;
    CHECK_FALSE(filter.startFrom({}));
    CHECK(degreesBetween(filter.getQuaternion(), {}) < 0.05);
}

TEST_CASE("The filters survive pauses and a time that goes back", "[imu-filters]") {
    using namespace puara_gestures;
    const Quaternion truth{0.8001031, 0.4619398, 0.1913417, 0.3314136};
    Imu9Axis imu{};
    imu.accl = seenByDevice(truth, {0.0, 0.0, 9.81});

    MadgwickQuaternionFilter madgwick;
    MahonyQuaternionFilter mahony(1.0, 0.1);
    KalmanQuaternionFilter kalman;
    for (OrientationFilter* filter : std::initializer_list<OrientationFilter*>{&madgwick, &mahony, &kalman}) {
        filter->updateWithTimestamp(imu, 1000000);
        // A minute without samples, while the device moved to its pose.
        CHECK(filter->updateWithTimestamp(imu, 61000000));
        CHECK(tiltError(*filter, truth) < 0.05);

        // The recording starts again.
        CHECK_FALSE(filter->updateWithTimestamp(imu, 1000000));
        CHECK(filter->updateWithTimestamp(imu, 1010000));
        // Madgwick always moves by 2 * beta radians per second, 0.11 degree here.
        CHECK(tiltError(*filter, truth) < 0.2);
    }
}

TEST_CASE("The filters follow the gyroscope", "[imu-filters]") {
    using namespace puara_gestures;
    using namespace puara_gestures::rotation_math;
    // A quarter turn about the vertical in one second, without a magnetometer.
    Imu9Axis imu{{0.0, 0.0, 1.0}, {0.0, 0.0, 90.0}, {}};
    MadgwickQuaternionFilter madgwick;
    MahonyQuaternionFilter mahony;
    KalmanQuaternionFilter kalman;
    const Quaternion expected = axisAngle({0.0, 0.0, 1.0}, pi / 2.0);
    for (OrientationFilter* filter : std::initializer_list<OrientationFilter*>{&madgwick, &mahony, &kalman}) {
        for (int i = 0; i < 100; i++) {
            filter->updateWithPeriod(imu, 0.01, true);
        }
        CHECK(degreesBetween(filter->getQuaternion(), expected) < 0.05);
        CHECK_FALSE(filter->updateWithPeriod(imu, 0.0, true));
    }
}
