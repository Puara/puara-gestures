#include <catch2/catch_all.hpp>
#include <algorithm>
#include <cmath>
#include <puara/descriptors/pointer.h>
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
    return puara_gestures::pointer_math::rotate({q.w, -q.x, -q.y, -q.z}, v);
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

TEST_CASE("Madgwick and Mahony filters keep the orientation of a resting device", "[imu-filters]") {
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
    }
}
