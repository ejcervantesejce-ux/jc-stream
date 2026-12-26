if(NOT TARGET OBS::jc-audio)
  add_subdirectory("${CMAKE_SOURCE_DIR}/shared/jc-audio" "${CMAKE_BINARY_DIR}/shared/jc-audio")
endif()

target_link_libraries(obs-studio PRIVATE OBS::jc-audio)

target_sources(
  obs-studio
  PRIVATE
    audio/AudioFilterView.cpp
    audio/AudioFilterView.hpp
    audio/EqualizerGraph.cpp
    audio/EqualizerGraph.hpp
    audio/MasterAudio.cpp
    audio/MasterAudio.hpp
    audio/MasterDock.cpp
    audio/MasterDock.hpp
)
