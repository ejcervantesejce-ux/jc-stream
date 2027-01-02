#pragma once

#include <worship/PhoneCamera.hpp>

#include <QTimer>
#include <QWidget>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace JCStream {

class WorshipDock;

/** The camera of each moment of the service and the phones. */
class CamerasPage : public QWidget {
	Q_OBJECT

	WorshipDock *worship;
	QWidget *grid;
	QLabel *empty;
	QPushButton *change;
	QPushButton *phone;
	PhoneCamera::Monitor monitor;
	QTimer timer;
	/** What is on screen, to not draw it again every time. */
	QString shown;

	void Update();

public:
	CamerasPage(QWidget *parent, WorshipDock *worship);
};

/** Whether JC Lyrics answers, and where it is. */
class LyricsPage : public QWidget {
	Q_OBJECT

	WorshipDock *worship;
	QLabel *state;
	QLabel *address;

	void Update();

public:
	LyricsPage(QWidget *parent, WorshipDock *worship);
};

} // namespace JCStream
