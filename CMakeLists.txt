cmake_minimum_required(VERSION 3.21...3.31)

project(
  puara-gestures
  VERSION 1.0.0
  DESCRIPTION "High-level gestural descriptors for digital musical instruments"
  HOMEPAGE_URL "https://github.com/Puara/puara-gestures"
  LANGUAGES CXX
)

# The descriptors and utilities are header-only. The library target also
# compiles the IMU_Sensor_Fusion orientation filter used by Roll and Tilt.
#
# Use from another CMake project:
#   add_subdirectory(puara-gestures)      # or FetchContent_MakeAvailable
#   target_link_libraries(my_app PRIVATE puara::gestures)

option(PUARA_GESTURES_BUNDLED_BOOST
  "Use the Boost headers in 3rdparty/ (OFF: use the project's Boost::headers or find_package(Boost))" ON)
option(PUARA_GESTURES_BUNDLED_EIGEN
  "Use the Eigen headers in 3rdparty/eigen (OFF: use Eigen3::Eigen when found, Eigen is optional)" ON)
option(PUARA_GESTURES_ENABLE_TESTING
  "Build the Catch2 tests in tests/" ${PROJECT_IS_TOP_LEVEL})

set(PUARA_GESTURES_3RDPARTY "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty")
set(PUARA_GESTURES_IMU_DIR "${PUARA_GESTURES_3RDPARTY}/IMU_Sensor_Fusion")

if(NOT EXISTS "${PUARA_GESTURES_IMU_DIR}/imu_orientation.cpp")
  message(FATAL_ERROR
    "puara-gestures: 3rdparty/IMU_Sensor_Fusion is missing. "
    "Run: git submodule update --init --recursive")
endif()

# Expose only the IMU header through the build tree, so consumers that bring
# their own Boost do not also get the bundled Boost from 3rdparty/.
configure_file(
  "${PUARA_GESTURES_IMU_DIR}/imu_orientation.h"
  "${CMAKE_CURRENT_BINARY_DIR}/include/IMU_Sensor_Fusion/imu_orientation.h"
  COPYONLY)

add_library(puara_gestures STATIC "${PUARA_GESTURES_IMU_DIR}/imu_orientation.cpp")
add_library(puara::gestures ALIAS puara_gestures)

target_include_directories(puara_gestures PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_BINARY_DIR}/include")
target_compile_features(puara_gestures PUBLIC cxx_std_17)
target_compile_definitions(puara_gestures PUBLIC $<$<BOOL:${WIN32}>:_USE_MATH_DEFINES>)

# Boost (header-only parts: circular_buffer, math constants)
if(PUARA_GESTURES_BUNDLED_BOOST)
  if(NOT EXISTS "${PUARA_GESTURES_3RDPARTY}/boost/circular_buffer.hpp")
    message(FATAL_ERROR
      "puara-gestures: 3rdparty/boost is missing. Run: git submodule update --init --recursive, "
      "or set PUARA_GESTURES_BUNDLED_BOOST=OFF to use your own Boost.")
  endif()
  target_include_directories(puara_gestures SYSTEM PUBLIC "${PUARA_GESTURES_3RDPARTY}")
else()
  if(NOT TARGET Boost::headers)
    find_package(Boost REQUIRED CONFIG)
  endif()
  target_link_libraries(puara_gestures PUBLIC Boost::headers)
endif()

# Eigen (optional: magnetometer calibration utilities test PUARA_HAS_EIGEN)
if(PUARA_GESTURES_BUNDLED_EIGEN)
  if(EXISTS "${PUARA_GESTURES_3RDPARTY}/eigen/Eigen/Core")
    target_include_directories(puara_gestures SYSTEM PUBLIC "${PUARA_GESTURES_3RDPARTY}/eigen")
  endif()
else()
  if(NOT TARGET Eigen3::Eigen)
    find_package(Eigen3 CONFIG QUIET)
  endif()
  if(TARGET Eigen3::Eigen)
    target_link_libraries(puara_gestures PUBLIC Eigen3::Eigen)
  endif()
endif()

if(PUARA_GESTURES_ENABLE_TESTING)
  enable_testing()
  add_subdirectory(tests)
endif()
