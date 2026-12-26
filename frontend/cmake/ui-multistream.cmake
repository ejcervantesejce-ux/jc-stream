if(NOT TARGET OBS::facedetection)
  add_subdirectory("${CMAKE_SOURCE_DIR}/deps/libfacedetection" libfacedetection)
endif()

target_link_libraries(obs-studio PRIVATE OBS::facedetection)

target_sources(
  obs-studio
  PRIVATE
    multistream/DelayMenu.cpp
    multistream/DelayMenu.hpp
    multistream/DestinationDialog.cpp
    multistream/DestinationDialog.hpp
    multistream/Destinations.cpp
    multistream/Destinations.hpp
    multistream/FaceFinder.cpp
    multistream/FaceFinder.hpp
    multistream/MultistreamDock.cpp
    multistream/MultistreamDock.hpp
    multistream/MultistreamEngine.cpp
    multistream/MultistreamEngine.hpp
    multistream/PlatformsDock.cpp
    multistream/PlatformsDock.hpp
    multistream/QualityDialog.cpp
    multistream/QualityDialog.hpp
    multistream/Rehearsal.cpp
    multistream/Rehearsal.hpp
    multistream/RehearsalBanner.cpp
    multistream/RehearsalBanner.hpp
    multistream/RehearsalDialog.cpp
    multistream/RehearsalDialog.hpp
    multistream/RehearsalReport.cpp
    multistream/RehearsalReport.hpp
    multistream/SpeedTest.cpp
    multistream/SpeedTest.hpp
    multistream/SubjectFollower.cpp
    multistream/SubjectFollower.hpp
    multistream/VerticalCanvas.cpp
    multistream/VerticalCanvas.hpp
    multistream/VerticalDock.cpp
    multistream/VerticalDock.hpp
    multistream/VerticalTwins.cpp
    multistream/VerticalTwins.hpp
)
