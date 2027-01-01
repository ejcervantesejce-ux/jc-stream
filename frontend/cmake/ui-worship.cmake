if(NOT TARGET qrcodegencpp::qrcodegencpp)
  find_package(qrcodegencpp REQUIRED)
endif()

target_link_libraries(obs-studio PRIVATE qrcodegencpp::qrcodegencpp)

target_sources(
  obs-studio
  PRIVATE
    worship/Countdown.cpp
    worship/Countdown.hpp
    worship/CountdownDialog.cpp
    worship/CountdownDialog.hpp
    worship/Drawing.cpp
    worship/Drawing.hpp
    worship/FormFields.cpp
    worship/FormFields.hpp
    worship/LyricsFinder.cpp
    worship/LyricsFinder.hpp
    worship/Overlay.cpp
    worship/Overlay.hpp
    worship/OverlayDialog.cpp
    worship/OverlayDialog.hpp
    worship/OverlayOutput.cpp
    worship/OverlayOutput.hpp
    worship/Overlays.cpp
    worship/Overlays.hpp
    worship/OverlaysDock.cpp
    worship/OverlaysDock.hpp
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
