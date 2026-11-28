# libwupstream (wup-homebrew's WUP Stream, as wup-melonds carries it): the real Wii U GamePad over Wi-Fi, running
# wup-homebrew and Cemu's GamePad app (gamepad/). H.264 for the GamePad's decoder with x264 and its patch
# (dependencies/vcpkg_overlay_ports/x264).
add_library(wupstream STATIC wupstream.c wupstream.h)
target_include_directories(wupstream PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
set_property(TARGET wupstream PROPERTY C_STANDARD 11) # (MSVC: C99's initializers and declarations)

find_path(X264_INCLUDE_DIR x264.h REQUIRED)
find_library(X264_LIBRARY NAMES x264 libx264 REQUIRED)
target_include_directories(wupstream PRIVATE "${X264_INCLUDE_DIR}")
target_link_libraries(wupstream PRIVATE "${X264_LIBRARY}" Threads::Threads)

if (WIN32)
	target_link_libraries(wupstream PRIVATE ws2_32 winmm)
	if (MSVC)
		find_package(PThreads4W REQUIRED)
		target_link_libraries(wupstream PRIVATE PThreads4W::PThreads4W)
	endif()
endif()

set_property(TARGET wupstream PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
