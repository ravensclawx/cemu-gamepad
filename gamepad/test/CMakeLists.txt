# wup-cemu's GamePad test: a small Wii U program (wut) that shows on the GamePad what Cemu's GamePad gets: buttons,
# sticks, touch, motion, the microphone's level, the camera, and the motor on A. Run it in wup-cemu with a real
# GamePad connected. Build (devkitPro's devkitPPC with wut, e.g. its Docker image):
#   $DEVKITPRO/portlibs/wiiu/bin/powerpc-eabi-cmake -S gamepad/test -B build-test && cmake --build build-test
cmake_minimum_required(VERSION 3.13)
project(gamepad_test C)
add_executable(gamepad_test main.c)
wut_create_rpx(gamepad_test)
