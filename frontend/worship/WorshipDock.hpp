#pragma once

#include "PhoneCamera.hpp"
#include "WorshipScenes.hpp"

#include <QWidget>

class QLabel;
class QPushButton;

namespace JCStream {

/** One big button for each moment of the service. */
class WorshipDock : public QWidget {
	Q_OBJECT

	WorshipScenes scenes;
	QTimer phoneTimer;
	PhoneCamera::Monitor monitor;

	QLabel *help;
	std::map<Moment, QPushButton *> buttons;
	QLabel *lyrics;
	QLabel *phones;
	QPushButton *connectPhone;
	QPushButton *setUp;

	void UpdateScenes();
	void UpdateCurrent();
	void UpdateLyricsState();
	void UpdatePhones();

	void Show(Moment moment);
	void SetUp();
	void ConnectPhone();

public:
	explicit WorshipDock(QWidget *parent);
};

} // namespace JCStream
