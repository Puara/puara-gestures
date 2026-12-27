#include <catch2/catch_all.hpp>

#include <filesystem>
#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <rapidcsv.h>
#include <string>
#include <vector>
#include <boost/math/constants/constants.hpp>

#include <puara/descriptors/heading.h>
#include <puara/utils/calibration.h>
#include <puara/utils/mahonyQuaternion.h>

using namespace Catch;
using namespace puara_gestures;
using namespace puara_gestures::utils;

#ifndef M_PI
#define M_PI boost::math::constants::pi<double>()
#endif

// This suite validates the trusted float-recorded magnetometer file only.
// The integer dataset is excluded from the core Catch2 validation so the
// calibration expectations remain aligned with the desired process.

static std::vector<Coord3D> loadMagnetometerCsv(const std::filesystem::path& csvPath)
{
    rapidcsv::Document doc(csvPath.string(), rapidcsv::LabelParams(0, -1), rapidcsv::SeparatorParams(','));
    std::vector<double> colX = doc.GetColumn<double>("magn_x");
    std::vector<double> colY = doc.GetColumn<double>("magn_y");
    std::vector<double> colZ = doc.GetColumn<double>("magn_z");

    std::vector<Coord3D> points;
    points.reserve(colX.size());
    for (size_t i = 0; i < colX.size(); ++i)
    {
        points.push_back({colX[i], colY[i], colZ[i]});
    }
    return points;
}

static std::vector<Coord3D> makeBiasedScaledSphere(size_t count)
{
    std::vector<Coord3D> samples;
    samples.reserve(count);

    for (size_t i = 0; i < count; ++i)
    {
        double longitude = 2.0 * M_PI * static_cast<double>(i) / static_cast<double>(count);
        double latitude = M_PI * static_cast<double>(i) / static_cast<double>(count) - M_PI / 2.0;
        double x = std::cos(latitude) * std::cos(longitude);
        double y = std::cos(latitude) * std::sin(longitude);
        double z = std::sin(latitude);

        x = x * 1.4 + 0.25;
        y = y * 0.7 - 0.12;
        z = z * 1.2 + 0.08;

        samples.push_back({x, y, z});
    }
    return samples;
}

TEST_CASE("Calibration: generateMagnetometerMatrices returns 0 on empty input", "[calibration]")
{
    Embedded_Magnetometer_Calibration calib;
    auto result = calib.generateMagnetometerMatrices(nullptr, 0);
    REQUIRE(result == 0);
}

TEST_CASE("Calibration: generateMagnetometerMatrices finds bias and scale on synthetic ellipsoid data", "[calibration]")
{
    auto samples = makeBiasedScaledSphere(48);
    Embedded_Magnetometer_Calibration calib(samples.size());

    auto result = calib.generateMagnetometerMatrices(samples.data(), samples.size());
    REQUIRE(result == 1);
    REQUIRE(calib.softIronMatrix.rows() == 3);
    REQUIRE(calib.softIronMatrix.cols() == 3);
    REQUIRE(calib.hardIronBias.size() == 3);
    REQUIRE(calib.enforceRadialEqualization == true);

    double radiusSum = 0.0;
    double radiusSqSum = 0.0;
    for (auto const& p : samples)
    {
        Imu9Axis raw;
        raw.magn = p;
        calib.applyMagnetometerCalibration(raw);
        Eigen::Vector3d calibrated{calib.myCalIMU.magn.x, calib.myCalIMU.magn.y, calib.myCalIMU.magn.z};
        double r = calibrated.norm();
        radiusSum += r;
        radiusSqSum += r * r;
    }

    double meanRadius = radiusSum / static_cast<double>(samples.size());
    double varRadius = radiusSqSum / static_cast<double>(samples.size()) - meanRadius * meanRadius;
    double stdRadius = std::sqrt(varRadius);

    REQUIRE(meanRadius == Approx(1.0).margin(0.25));
    REQUIRE(stdRadius < 0.2);
}

TEST_CASE("Calibration: applyMagnetometerCalibration removes hard-iron bias", "[calibration]")
{
    Embedded_Magnetometer_Calibration calib;
    calib.softIronMatrix = Eigen::MatrixXd::Identity(3, 3);
    calib.hardIronBias << 0.5, -0.5, 1.0;

    Imu9Axis raw;
    raw.magn = {1.5, -1.0, 2.0};

    calib.applyMagnetometerCalibration(raw);

    REQUIRE(calib.myCalIMU.magn.x == Approx(1.0));
    REQUIRE(calib.myCalIMU.magn.y == Approx(-0.5));
    REQUIRE(calib.myCalIMU.magn.z == Approx(1.0));
}

static void verifySphereLikeCalibration(Embedded_Magnetometer_Calibration& calib, std::vector<Coord3D> const& samples)
{
    std::vector<Eigen::Vector3d> calibratedPoints;
    calibratedPoints.reserve(samples.size());
    for (auto const& p : samples)
    {
        Imu9Axis raw;
        raw.magn = p;
        calib.applyMagnetometerCalibration(raw);
        calibratedPoints.emplace_back(calib.myCalIMU.magn.x, calib.myCalIMU.magn.y, calib.myCalIMU.magn.z);
    }

    double radiusSum = 0.0;
    double radiusSqSum = 0.0;
    double radiusMin = std::numeric_limits<double>::infinity();
    double radiusMax = 0.0;
    Eigen::Vector3d mean = Eigen::Vector3d::Zero();

    for (auto const& v : calibratedPoints)
    {
        double r = v.norm();
        radiusSum += r;
        radiusSqSum += r * r;
        radiusMin = std::min(radiusMin, r);
        radiusMax = std::max(radiusMax, r);
        mean += v;
    }

    mean /= static_cast<double>(calibratedPoints.size());
    double meanRadius = radiusSum / static_cast<double>(calibratedPoints.size());
    double varRadius = radiusSqSum / static_cast<double>(calibratedPoints.size()) - meanRadius * meanRadius;
    double stdRadius = std::sqrt(varRadius);

    REQUIRE(mean.norm() < 0.1);
    REQUIRE(meanRadius == Approx(1.0).margin(0.25));
    REQUIRE(stdRadius < 0.12);
    REQUIRE((radiusMax - radiusMin) < 0.55);
}

TEST_CASE("Calibration: generateMagnetometerMatrices with magnetometer_raw_floats.csv yields sphere-like calibrated field", "[calibration][csv]")
{
    std::filesystem::path csvPath = std::filesystem::path(__FILE__).parent_path() / "data" / "magnetometer_raw_floats.csv";
    REQUIRE(std::filesystem::exists(csvPath));

    auto samples = loadMagnetometerCsv(csvPath);
    REQUIRE(samples.size() > 100);

    Embedded_Magnetometer_Calibration calib(samples.size());
    REQUIRE(calib.generateMagnetometerMatrices(samples.data(), samples.size()) == 1);
    REQUIRE(calib.enforceRadialEqualization == true);
    verifySphereLikeCalibration(calib, samples);
}

// ---------------------------------------------------------------------------
// EllipsoidCalibration (ellipsoid fit)
// ---------------------------------------------------------------------------

namespace
{
double length(const Coord3D& v)
{
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

// Directions spread evenly over the sphere (Fibonacci lattice).
std::vector<Eigen::Vector3d> directions(int count)
{
    std::vector<Eigen::Vector3d> all;
    for (int i = 0; i < count; ++i)
    {
        const double z = 1.0 - (2.0 * i + 1.0) / count;
        const double angle = i * M_PI * (3.0 - std::sqrt(5.0));
        const double r = std::sqrt(1.0 - z * z);
        all.push_back({r * std::cos(angle), r * std::sin(angle), z});
    }
    return all;
}

// A magnetometer with a hard iron and a soft iron error, whose ellipsoid is
// turned with respect to the axes of the sensor.
struct DistortedSensor
{
    double unit = 1.0;
    Eigen::Vector3d offset{1.3, -0.7, 2.6};
    double noise = 0.0;
    std::mt19937 rng{42};

    Coord3D read(const Eigen::Vector3d& field)
    {
        Eigen::Matrix3d softIron;
        softIron << 1.15, 0.08, -0.05, //
            0.08, 0.90, 0.10,          //
            -0.05, 0.10, 1.02;
        std::normal_distribution<double> normal(0.0, 1.0);
        const Eigen::Vector3d random(normal(rng), normal(rng), normal(rng));
        const Eigen::Vector3d r = unit * (softIron * field + offset + noise * random);
        return {r.x(), r.y(), r.z()};
    }

    // Largest angle between the real field and the calibrated reading, in degrees.
    double worstError(const EllipsoidCalibration& calibration)
    {
        DistortedSensor quiet = *this;
        quiet.noise = 0.0;
        double worst = 0.0;
        for (const auto& field : directions(500))
        {
            const Coord3D c = calibration.apply(quiet.read(field));
            const Eigen::Vector3d v{c.x, c.y, c.z};
            worst = std::max(worst, std::atan2(v.cross(field).norm(), v.dot(field)));
        }
        return worst * 180.0 / M_PI;
    }
};
}

TEST_CASE("EllipsoidCalibration does nothing before a calibration", "[calibration][ellipsoid]")
{
    EllipsoidCalibration calibration;
    const Coord3D v = calibration.apply({0.1, -0.2, 0.3});
    CHECK(v.x == 0.1);
    CHECK(v.y == -0.2);
    CHECK(v.z == 0.3);
    CHECK_FALSE(calibration.calibrated);
}

TEST_CASE("EllipsoidCalibration recovers a distorted field in any unit", "[calibration][ellipsoid]")
{
    // Gauss, microtesla, and the raw counts of a sensor.
    for (double unit : {0.5, 50.0, 3000.0})
    {
        CAPTURE(unit);
        DistortedSensor sensor;
        sensor.unit = unit;
        EllipsoidCalibration calibration;
        for (const auto& field : directions(200))
            calibration.add(sensor.read(field));

        REQUIRE(calibration.fit());
        CHECK(calibration.calibrated);
        CHECK(calibration.error < 1e-6);
        CHECK(calibration.uncertainty < 1e-6);
        CHECK(calibration.bias.x == Approx(1.3 * unit));
        CHECK(calibration.bias.y == Approx(-0.7 * unit));
        CHECK(calibration.bias.z == Approx(2.6 * unit));
        CHECK(sensor.worstError(calibration) < 1e-4);
    }
}

TEST_CASE("EllipsoidCalibration scales its readings to the radius", "[calibration][ellipsoid]")
{
    DistortedSensor sensor;
    EllipsoidCalibration calibration;
    calibration.radius = 0.55;
    for (const auto& field : directions(200))
        calibration.add(sensor.read(field));
    REQUIRE(calibration.fit());
    CHECK(length(calibration.apply(sensor.read({0.0, 0.6, 0.8}))) == Approx(0.55));
}

TEST_CASE("EllipsoidCalibration measures the noise of the readings", "[calibration][ellipsoid]")
{
    DistortedSensor sensor;
    sensor.noise = 0.02;
    EllipsoidCalibration calibration;
    for (const auto& field : directions(500))
        calibration.add(sensor.read(field));
    REQUIRE(calibration.fit());
    CHECK(calibration.error == Approx(0.02).margin(0.004));
    CHECK(sensor.worstError(calibration) < 1.0);
}

TEST_CASE("EllipsoidCalibration refuses readings that miss some directions", "[calibration][ellipsoid]")
{
    DistortedSensor sensor;
    sensor.noise = 0.01;
    EllipsoidCalibration calibration;
    for (const auto& field : directions(300))
        calibration.add(sensor.read(field));
    REQUIRE(calibration.fit());
    const Coord3D bias = calibration.bias;

    // Turned about one axis only, so the readings lie in a plane.
    calibration.clear();
    CHECK(calibration.count() == 0);
    for (int i = 0; i < 300; ++i)
        calibration.add(sensor.read({std::cos(i * 0.1), std::sin(i * 0.1), 0.0}));
    CHECK_FALSE(calibration.fit());
    CHECK(calibration.uncertainty > calibration.maxUncertainty);

    // The same without noise, along an axis of the sensor and at an angle.
    for (double slope : {0.0, 0.7})
    {
        EllipsoidCalibration flat;
        for (int i = 0; i < 300; ++i)
        {
            const double x = std::cos(i * 0.1), y = std::sin(i * 0.1);
            flat.add({x, y * std::cos(slope), y * std::sin(slope)});
        }
        CHECK_FALSE(flat.fit());
    }

    // Leaned by 60 degrees at most.
    calibration.clear();
    for (const auto& field : directions(1200))
        if (field.z() > 0.5)
            calibration.add(sensor.read(field));
    CHECK(calibration.count() == 300);
    CHECK_FALSE(calibration.fit());
    CHECK(calibration.uncertainty > calibration.maxUncertainty);

    // The earlier calibration stays.
    CHECK(calibration.calibrated);
    CHECK(calibration.bias.x == bias.x);
    CHECK(calibration.bias.y == bias.y);
    CHECK(calibration.bias.z == bias.z);
}

TEST_CASE("EllipsoidCalibration refuses readings that are not on an ellipsoid", "[calibration][ellipsoid]")
{
    // A steel table under the device adds to the field in half of the poses.
    DistortedSensor sensor;
    EllipsoidCalibration calibration;
    int i = 0;
    for (const auto& field : directions(300))
        calibration.add(sensor.read(++i % 2 ? field : Eigen::Vector3d(1.3 * field)));
    CHECK_FALSE(calibration.fit());
    CHECK(calibration.error > calibration.maxError);

    // One wrong value from the sensor.
    calibration.clear();
    for (const auto& field : directions(300))
        calibration.add(sensor.read(field));
    calibration.add({14000.0, 0.0, 0.0});
    CHECK_FALSE(calibration.fit());

    // clear() forgets that value.
    calibration.clear();
    for (const auto& field : directions(300))
        calibration.add(sensor.read(field));
    CHECK(calibration.fit());
    CHECK(calibration.error < 1e-6);
    CHECK(sensor.worstError(calibration) < 1e-4);

    // Noisy readings in every direction, and enough of them to average it.
    calibration.clear();
    sensor.noise = 0.08;
    for (const auto& field : directions(4000))
        calibration.add(sensor.read(field));
    CHECK_FALSE(calibration.fit());
    CHECK(calibration.error > calibration.maxError);
    CHECK(calibration.uncertainty < calibration.maxUncertainty);
}

TEST_CASE("EllipsoidCalibration needs enough different readings", "[calibration][ellipsoid]")
{
    DistortedSensor sensor;
    EllipsoidCalibration calibration;
    CHECK_FALSE(calibration.fit());

    // The loop reads each value of the sensor three times.
    for (const auto& field : directions(99))
        for (int i = 0; i < 3; ++i)
            calibration.add(sensor.read(field));
    CHECK(calibration.count() == 99);
    CHECK_FALSE(calibration.fit());
    calibration.add(sensor.read({1.0, 0.0, 0.0}));
    CHECK(calibration.fit());
}

TEST_CASE("EllipsoidCalibration can stop as soon as the readings are enough", "[calibration][ellipsoid]")
{
    // The device turns about an axis that itself turns slowly.
    DistortedSensor sensor;
    sensor.noise = 0.01;
    EllipsoidCalibration calibration;
    int readings = 0;
    while (!calibration.fit() && readings < 2000)
    {
        const double lean = readings * 0.004;
        const double x = std::cos(readings * 0.1), y = std::sin(readings * 0.1);
        calibration.add(sensor.read({x, y * std::cos(lean), y * std::sin(lean)}));
        ++readings;
    }
    CHECK(calibration.calibrated);
    CHECK(readings > 100);
    CHECK(sensor.worstError(calibration) < 5.0);
}

TEST_CASE("EllipsoidCalibration fits the recorded readings", "[calibration][ellipsoid][csv]")
{
    const auto samples = loadMagnetometerCsv(
        std::filesystem::path(__FILE__).parent_path() / "data" / "magnetometer_raw_floats.csv");
    EllipsoidCalibration calibration;
    for (const auto& s : samples)
        calibration.add(s);
    REQUIRE(calibration.fit());
    CHECK(calibration.error < 0.04);
    CHECK(calibration.uncertainty < 0.01);

    // The ellipsoid is closer to the readings than the scaling of each axis.
    Embedded_Magnetometer_Calibration scaling(samples.size());
    REQUIRE(scaling.generateMagnetometerMatrices(samples.data(), samples.size()) == 1);
    scaling.enforceRadialEqualization = false;
    double fitSquares = 0.0, scalingSquares = 0.0;
    for (const auto& s : samples)
    {
        fitSquares += std::pow(length(calibration.apply(s)) - 1.0, 2);
        scaling.applyMagnetometerCalibration({{}, {}, s});
        scalingSquares += std::pow(length(scaling.myCalIMU.magn) - 1.0, 2);
    }
    CHECK(fitSquares < scalingSquares);

    // Half of the recording gives almost the same calibration.
    EllipsoidCalibration half;
    for (size_t i = 0; i < samples.size() / 2; ++i)
        half.add(samples[i]);
    REQUIRE(half.fit());
    CHECK(length({half.bias.x - calibration.bias.x, half.bias.y - calibration.bias.y,
                  half.bias.z - calibration.bias.z}) < 0.02);
}

// ---------------------------------------------------------------------------
// ImuCalibration
// ---------------------------------------------------------------------------

namespace
{
constexpr double degree = M_PI / 180.0;

// An IMU with errors in both sensors, in a magnetic field that points to the
// north and down.
struct FaultyImu
{
    double inclination = 70.0;
    Eigen::Matrix3d magnAxes = Eigen::AngleAxisd(
        3.0 * degree, Eigen::Vector3d(1.0, -2.0, 1.5).normalized()).toRotationMatrix();
    double noise = 0.0;
    double movement = 0.0;
    std::mt19937 rng{7};

    Eigen::Vector3d random()
    {
        std::normal_distribution<double> normal(0.0, 1.0);
        return {normal(rng), normal(rng), normal(rng)};
    }

    Eigen::Vector3d north() const
    {
        return {std::cos(inclination * degree), 0.0, -std::sin(inclination * degree)};
    }

    // `pose` turns device coordinates into room coordinates.
    Imu9Axis read(const Eigen::Quaterniond& pose, const Eigen::Vector3d& magnet = {0, 0, 0})
    {
        Eigen::Matrix3d softIron;
        softIron << 1.15, 0.08, -0.05, //
            0.08, 0.90, 0.10,          //
            -0.05, 0.10, 1.02;
        const Eigen::Vector3d a
            = 9.81 * (Eigen::Vector3d(1.01, 0.98, 1.02).asDiagonal()
                          * (pose.conjugate() * Eigen::Vector3d::UnitZ() + movement * random())
                      + Eigen::Vector3d(0.04, -0.03, 0.05));
        const Eigen::Vector3d m
            = 50.0 * (softIron * magnAxes * (pose.conjugate() * (north() + magnet))
                      + Eigen::Vector3d(1.3, -0.7, 2.6) + noise * random());
        return {{a.x(), a.y(), a.z()}, {1.0, 2.0, 3.0}, {m.x(), m.y(), m.z()}};
    }

    // The performer turns the device in the hand.
    void turn(ImuCalibration& calibration, int samples, std::vector<Imu9Axis>* copy = nullptr)
    {
        Eigen::Quaterniond pose = Eigen::Quaterniond::Identity();
        Eigen::Vector3d axis = Eigen::Vector3d::UnitX();
        for (int i = 0; i < samples; ++i)
        {
            axis = (axis + 0.15 * random()).normalized();
            pose = (pose * Eigen::Quaterniond(Eigen::AngleAxisd(0.1, axis))).normalized();
            const Imu9Axis imu = read(pose);
            calibration.add(imu);
            if (copy)
                copy->push_back(imu);
        }
    }

    // Largest error of the heading in 300 poses with X at 45 degrees at most
    // from the horizon, in degrees.
    template <typename Correction>
    double worstHeadingWith(Correction&& correct)
    {
        FaultyImu quiet = *this;
        quiet.noise = quiet.movement = 0.0;
        Heading heading;
        double worst = 0.0;
        for (const auto& d : directions(300))
        {
            const double yaw = std::atan2(d.y(), d.x());
            const Eigen::Quaterniond pose
                = Eigen::AngleAxisd(yaw, Eigen::Vector3d::UnitZ())
                  * Eigen::AngleAxisd(0.25 * M_PI * d.z(), Eigen::Vector3d::UnitY())
                  * Eigen::AngleAxisd(7.0 * yaw, Eigen::Vector3d::UnitX());
            const double found = heading.update(correct(quiet.read(pose)));
            worst = std::max(worst, std::abs(std::remainder(found + yaw / degree, 360.0)));
        }
        return worst;
    }

    double worstHeading(const ImuCalibration& calibration)
    {
        return worstHeadingWith([&](const Imu9Axis& imu) { return calibration.apply(imu); });
    }
};
}

TEST_CASE("ImuCalibration does nothing before a calibration", "[calibration][imu]")
{
    ImuCalibration calibration;
    const Imu9Axis imu = calibration.apply({{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}, {7.0, 8.0, 9.0}});
    CHECK(imu.accl.y == 2.0);
    CHECK(imu.gyro.y == 5.0);
    CHECK(imu.magn.y == 8.0);
    CHECK_FALSE(calibration.disturbed(imu.magn, {}));
    CHECK_FALSE(calibration.fit());
    CHECK_FALSE(calibration.calibrated);
}

TEST_CASE("ImuCalibration recovers a faulty IMU", "[calibration][imu]")
{
    // Montreal, Quito, and a city in the south.
    for (double inclination : {70.0, 0.0, -38.0})
    {
        CAPTURE(inclination);
        FaultyImu device;
        device.inclination = inclination;
        ImuCalibration calibration;
        calibration.accl.radius = 9.81;
        device.turn(calibration, 400);

        REQUIRE(calibration.fit());
        CHECK(calibration.calibrated);
        CHECK(calibration.error < 1e-6);
        CHECK(calibration.uncertainty < 1e-6);
        CHECK(calibration.inclination == Approx(inclination).margin(1e-4));
        CHECK(device.worstHeading(calibration) < 1e-3);

        const Imu9Axis flat = calibration.apply(device.read(Eigen::Quaterniond::Identity()));
        CHECK(flat.accl.x == Approx(0.0).margin(1e-6));
        CHECK(flat.accl.z == Approx(9.81));
        CHECK(flat.gyro.y == 2.0);
        CHECK(flat.magn.x == Approx(device.north().x()).margin(1e-6));
        CHECK(flat.magn.y == Approx(0.0).margin(1e-6));
        CHECK(flat.magn.z == Approx(device.north().z()).margin(1e-6));
    }
}

TEST_CASE("ImuCalibration finds a magnetometer with other axes", "[calibration][imu]")
{
    const Eigen::Vector3d x = Eigen::Vector3d::UnitX(), z = Eigen::Vector3d::UnitZ();
    const Eigen::Vector3d any = Eigen::Vector3d(0.3, 0.9, -0.5).normalized();
    for (const auto& turn :
         {Eigen::AngleAxisd(0.0, x), Eigen::AngleAxisd(M_PI, x), Eigen::AngleAxisd(M_PI / 2.0, z),
          Eigen::AngleAxisd(2.0, any)})
    {
        CAPTURE(turn.angle(), turn.axis().transpose());
        FaultyImu device;
        device.magnAxes = turn.toRotationMatrix();
        device.noise = 0.01;
        device.movement = 0.01;
        ImuCalibration calibration;
        device.turn(calibration, 2000);
        REQUIRE(calibration.fit());
        CHECK(calibration.inclination == Approx(70.0).margin(1.0));
        CHECK(device.worstHeading(calibration) < 5.0);
    }
}

TEST_CASE("ImuCalibration gives a better heading than the magnetometer alone", "[calibration][imu]")
{
    FaultyImu device;
    device.noise = 0.01;
    device.movement = 0.02;
    ImuCalibration calibration;
    device.turn(calibration, 2000);
    REQUIRE(calibration.fit());

    const double both = device.worstHeading(calibration);
    const double magnetometer = device.worstHeadingWith([&](Imu9Axis imu) {
        imu.magn = calibration.magn.apply(imu.magn);
        return imu;
    });
    CAPTURE(both, magnetometer);
    CHECK(both < 4.0);
    CHECK(magnetometer > 10.0);
}

TEST_CASE("ImuCalibration finds the best turn between the sensors", "[calibration][imu]")
{
    FaultyImu device;
    device.noise = 0.02;
    device.movement = 0.03;
    std::vector<Imu9Axis> samples;
    ImuCalibration calibration;
    calibration.accl.maxUncertainty = calibration.magn.maxUncertainty = 1.0;
    calibration.maxUncertainty = 1.0;
    device.turn(calibration, 200, &samples); // a short movement is the hardest
    REQUIRE(calibration.fit());

    // How much the angle between gravity and the field changes in the samples,
    // when the calibrated field is turned a little more.
    const auto spread = [&](const Eigen::Vector3d& turn) {
        const Eigen::Quaterniond more(1.0, turn.x(), turn.y(), turn.z());
        double sum = 0.0, squares = 0.0;
        for (const auto& sample : samples)
        {
            const Imu9Axis imu = calibration.apply(sample);
            const Eigen::Vector3d up(imu.accl.x, imu.accl.y, imu.accl.z);
            const Eigen::Vector3d field(imu.magn.x, imu.magn.y, imu.magn.z);
            const double slope = up.dot(more.normalized() * field);
            sum += slope;
            squares += slope * slope;
        }
        const double mean = sum / samples.size();
        return std::sqrt(squares / samples.size() - mean * mean);
    };
    const double best = spread({0.0, 0.0, 0.0});
    CHECK(calibration.error == Approx(best).epsilon(0.001));
    for (int axis = 0; axis < 3; ++axis)
        for (double sign : {-1.0, 1.0})
            CHECK(spread(0.001 * sign * Eigen::Vector3d::Unit(axis)) > best);
}

TEST_CASE("ImuCalibration refuses a bad movement and keeps the previous calibration", "[calibration][imu]")
{
    FaultyImu device;
    ImuCalibration calibration;
    device.turn(calibration, 400);
    REQUIRE(calibration.fit());
    const double before = calibration.magnBias.x;

    SECTION("too fast")
    {
        device.movement = 0.15;
        calibration.clear();
        CHECK(calibration.count() == 0);
        device.turn(calibration, 2000);
        CHECK_FALSE(calibration.fit());
        CHECK(calibration.accl.error > calibration.accl.maxError);
        CHECK(calibration.magn.error < calibration.magn.maxError);
    }
    SECTION("one sensor is refused")
    {
        device.turn(calibration, 400);
        calibration.accl.maxError = -1.0;
        CHECK_FALSE(calibration.fit());
        calibration.accl.maxError = 0.05;
        calibration.magn.maxError = -1.0;
        CHECK_FALSE(calibration.fit());
    }
    SECTION("about one axis")
    {
        calibration.clear();
        for (int i = 0; i < 400; ++i)
            calibration.add(device.read(
                Eigen::Quaterniond(Eigen::AngleAxisd(0.1 * i, Eigen::Vector3d::UnitZ()))));
        CHECK_FALSE(calibration.fit());
        CHECK(calibration.uncertainty == 1.0);
    }
    SECTION("the field turns during the calibration")
    {
        // Each sensor alone is right, and they do not agree.
        calibration.clear();
        device.turn(calibration, 4000);
        device.inclination = 40.0;
        device.turn(calibration, 4000);
        CHECK_FALSE(calibration.fit());
        CHECK(calibration.accl.error < 1e-6);
        CHECK(calibration.magn.error < 1e-6);
        CHECK(calibration.error > calibration.maxError);
        CHECK(calibration.uncertainty < calibration.maxUncertainty);
    }
    SECTION("the field is steep, and the readings are noisy")
    {
        calibration.clear();
        device.inclination = 82.0;
        device.noise = 0.02;
        device.movement = 0.03;
        device.turn(calibration, 1500);
        CHECK_FALSE(calibration.fit());
        CHECK(calibration.accl.calibrated);
        CHECK(calibration.error < calibration.maxError);
        CHECK(calibration.uncertainty > calibration.maxUncertainty);
        CHECK(calibration.uncertainty < 0.05);
    }
    SECTION("the field is vertical")
    {
        calibration.clear();
        device.inclination = 90.0;
        device.turn(calibration, 400);
        CHECK_FALSE(calibration.fit());
        CHECK(calibration.uncertainty == 1.0);
    }
    CHECK(calibration.calibrated);
    CHECK(calibration.magnBias.x == before);
    CHECK(calibration.inclination == Approx(70.0));
    CHECK(FaultyImu{}.worstHeading(calibration) < 1e-3);
}

TEST_CASE("ImuCalibration ignores a magnetometer reading that did not change", "[calibration][imu]")
{
    FaultyImu device;
    ImuCalibration calibration;
    Imu9Axis imu = device.read(Eigen::Quaterniond::Identity());
    calibration.add(imu);
    imu.accl.x += 1.0;
    calibration.add(imu);
    CHECK(calibration.count() == 1);
    CHECK(calibration.accl.count() == 1);
}

TEST_CASE("ImuCalibration detects a magnet near the device", "[calibration][imu]")
{
    FaultyImu device;
    ImuCalibration calibration;
    calibration.magn.radius = 50.0;
    device.turn(calibration, 400);
    REQUIRE(calibration.fit());

    const auto disturbed = [&](const Eigen::Vector3d& magnet) {
        const Eigen::Quaterniond pose(Eigen::AngleAxisd(1.0, Eigen::Vector3d(1, 2, 3).normalized()));
        return calibration.disturbed(
            calibration.apply(device.read(pose, magnet)).magn,
            {pose.w(), pose.x(), pose.y(), pose.z()});
    };
    CHECK_FALSE(disturbed({0.0, 0.0, 0.0}));
    CHECK_FALSE(disturbed({0.0, 0.0, 0.01}));
    CHECK(disturbed(0.15 * device.north()));  // stronger, at the same angle
    CHECK(disturbed(-0.15 * device.north())); // weaker
    // As strong, at another angle.
    CHECK(disturbed(Eigen::AngleAxisd(0.2, Eigen::Vector3d::UnitY()) * device.north() - device.north()));
    CHECK(disturbed({0.0, 0.3, 0.0})); // from the side

    calibration.maxDisturbance = 0.5;
    CHECK_FALSE(disturbed(0.15 * device.north()));
}

TEST_CASE("disturbed() protects the heading of a filter from a speaker", "[calibration][imu]")
{
    FaultyImu device;
    ImuCalibration calibration;
    device.turn(calibration, 400);
    REQUIRE(calibration.fit());

    // The device turns slowly about the vertical, and passes near a speaker from
    // 5 to 15 seconds.
    const double rate = 0.3;
    double worst[2] = {0.0, 0.0};
    for (bool protect : {false, true})
    {
        MahonyQuaternionFilter filter;
        filter.tare(); // it must not change the result
        for (int i = 0; i < 2000; ++i)
        {
            const double angle = 0.01 * rate * i;
            const Eigen::Quaterniond pose(Eigen::AngleAxisd(angle, Eigen::Vector3d::UnitZ()));
            const bool speaker = i > 500 && i < 1500;
            Imu9Axis imu = calibration.apply(
                device.read(pose, {0.0, speaker ? 0.3 : 0.0, 0.0}));
            imu.gyro = {0.0, 0.0, rate + 0.002}; // with a small bias
            if (protect && calibration.disturbed(imu.magn, filter.quaternion))
                imu.magn = {};
            filter.startOrUpdate(imu, 0.01);
            double roll = 0.0, pitch = 0.0, yaw = 0.0;
            filter.getEulerRadians(roll, pitch, yaw);
            worst[protect] = std::max(
                worst[protect], std::abs(std::remainder(yaw - angle, 2.0 * M_PI)) / degree);
        }
    }
    CHECK(worst[false] > 30.0);
    CHECK(worst[true] < 3.0);
}
