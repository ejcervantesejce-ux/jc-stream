#pragma once

#include "WorshipScenes.hpp"

#include <QWidget>

class QLabel;
class QPushButton;

namespace JCStream {

/** One big button for each moment of the service. */
class WorshipDock : public QWidget {
	Q_OBJECT

	WorshipScenes scenes;

	QLabel *help;
	std::map<Moment, QPushButton *> buttons;
	QLabel *lyrics;
	QPushButton *setUp;

	void UpdateScenes();
	void UpdateCurrent();
	void UpdateLyricsState();

	void Show(Moment moment);
	void SetUp();

public:
	explicit WorshipDock(QWidget *parent);
};

} // namespace JCStream
