if(NOT TARGET qrcodegencpp::qrcodegencpp)
  find_package(qrcodegencpp REQUIRED)
endif()

target_link_libraries(obs-studio PRIVATE qrcodegencpp::qrcodegencpp)

target_sources(
  obs-studio
  PRIVATE
    worship/LowerThirdDialog.cpp
    worship/LowerThirdDialog.hpp
    worship/LowerThirds.cpp
    worship/LowerThirds.hpp
    worship/LowerThirdsDock.cpp
    worship/LowerThirdsDock.hpp
    worship/LyricsFinder.cpp
    worship/LyricsFinder.hpp
    worship/PhoneCamera.cpp
    worship/PhoneCamera.hpp
    worship/PhoneDialog.cpp
    worship/PhoneDialog.hpp
    worship/PictureDialog.cpp
    worship/PictureDialog.hpp
    worship/ReadyScene.cpp
    worship/ReadyScene.hpp
    worship/ReadySceneDialog.cpp
    worship/ReadySceneDialog.hpp
    worship/ReadySceneGallery.cpp
    worship/ReadySceneGallery.hpp
    worship/SceneButton.cpp
    worship/SceneButton.hpp
    worship/SceneButtonDialog.cpp
    worship/SceneButtonDialog.hpp
    worship/SceneButtons.cpp
    worship/SceneButtons.hpp
    worship/SceneButtonsPanel.cpp
    worship/SceneButtonsPanel.hpp
    worship/WorshipDock.cpp
    worship/WorshipDock.hpp
    worship/WorshipScenes.cpp
    worship/WorshipScenes.hpp
    worship/WorshipSetupDialog.cpp
    worship/WorshipSetupDialog.hpp
)
