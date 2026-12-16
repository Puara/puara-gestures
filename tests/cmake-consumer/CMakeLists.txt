cmake_minimum_required(VERSION 3.21)
project(puara_gestures_consumer LANGUAGES CXX)

# Builds a small program against the root CMakeLists.txt the way another
# project would (add_subdirectory and puara::gestures). CI configures it with
# the bundled Boost and with a system Boost (PUARA_GESTURES_BUNDLED_BOOST=OFF).

add_subdirectory(../.. puara-gestures)

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE puara::gestures)

enable_testing()
add_test(NAME consumer COMMAND consumer)
