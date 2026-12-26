cmake_minimum_required(VERSION 3.28...3.30)

add_library(jc-audio INTERFACE)
add_library(OBS::jc-audio ALIAS jc-audio)

target_sources(jc-audio INTERFACE jc-audio-dsp.h jc-audio-master.h jc-audio-settings.h)

target_include_directories(jc-audio INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
