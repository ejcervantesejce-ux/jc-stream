cmake_minimum_required(VERSION 3.28...3.30)

add_library(facedetection OBJECT)
add_library(OBS::facedetection ALIAS facedetection)

target_sources(
  facedetection
  PRIVATE src/facedetectcnn-data.cpp src/facedetectcnn-model.cpp src/facedetectcnn.cpp
  PUBLIC src/facedetectcnn.h src/facedetection_export.h
)

target_include_directories(facedetection PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_compile_definitions(facedetection PRIVATE _ENABLE_NEON)
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "(aarch64|arm64|ARM64)" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
  find_package(SIMDe REQUIRED)
  # The target is not linked, because it does not exist in the folder of the application, which bundles its dependencies.
  target_include_directories(facedetection PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/simd" "${SIMDe_INCLUDE_DIR}")
endif()

# It is third-party code, so its warnings are not errors here.
if(MSVC)
  target_compile_options(facedetection PRIVATE /w)
else()
  target_compile_options(facedetection PRIVATE -w)
endif()

set_target_properties(facedetection PROPERTIES FOLDER deps COMPILE_WARNING_AS_ERROR OFF)
