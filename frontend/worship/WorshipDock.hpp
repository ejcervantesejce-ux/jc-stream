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
	/** Before the panels that show them. */
	SceneButtons otherScenes;
	SceneButtonsPanel *sceneButtons;
	bool cards;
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

public:
	/** @param cards pictures of the scenes side by side, for the wide panel of the studio. */
	explicit WorshipDock(QWidget *parent, bool cards = false);

	void SetUp();
	void ConnectPhone();
	WorshipScenes &Scenes() { return scenes; }
	SceneButtons &OtherScenes() { return otherScenes; }
	/** As if the button with that number was pressed. */
	void ShowNumber(int number);

signals:
	/** The line about the countdown changed. Empty if there is none on air. */
	void CountdownChanged(const QString &text, bool good);
};

} // namespace JCStream
