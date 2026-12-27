#pragma once

#include "Countdown.hpp"
#include "PhoneCamera.hpp"
#include "SceneButtonsPanel.hpp"
#include "WorshipScenes.hpp"

#include <QWidget>

class QLabel;
class QPushButton;
class QScrollArea;

namespace JCStream {

class SceneButton;

/** One big button for each moment of the service. */
class WorshipDock : public QWidget {
	Q_OBJECT

	WorshipScenes scenes;
	Countdown countdown;
	QTimer countdownTimer;
	QTimer phoneTimer;
	PhoneCamera::Monitor monitor;

	QScrollArea *scroll;
	QLabel *help;
	std::map<Moment, SceneButton *> buttons;
	QLabel *countdownState;
	QLabel *lyrics;
	QLabel *phones;
	SceneButtonsPanel *sceneButtons;
	QPushButton *connectPhone;
	QPushButton *setUp;

	void UpdateScenes();
	void UpdateWidth();
	void UpdateCurrent();
	void UpdateCountdown();
	void UpdateLyricsState();
	void UpdatePhones();

	void Show(Moment moment);
	void Rename(Moment moment);
	void SetUp();
	void ConnectPhone();

public:
	explicit WorshipDock(QWidget *parent);
};

} // namespace JCStream
