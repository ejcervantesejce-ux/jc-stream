#pragma once

#include "LyricsFinder.hpp"
#include "WorshipScenes.hpp"

#include <QDialog>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;

namespace JCStream {

/** Asks for the camera of each moment and for the address of JC Lyrics. */
class WorshipSetupDialog : public QDialog {
	Q_OBJECT

	std::vector<Camera> cameras;
	std::map<Moment, QComboBox *> selectors;
	LyricsFinder finder;
	QComboBox *address;
	QPushButton *search;
	QLabel *searchResult;
	QSpinBox *soundDelay;
	QPushButton *accept;

	void Search();
	void SearchFinished(const QStringList &addresses);

public:
	WorshipSetupDialog(QWidget *parent, const WorshipScenes *scenes);

	WorshipScenes::Cameras SelectedCameras() const;
	QUrl Address() const;
	int SoundDelay() const;
};

} // namespace JCStream
