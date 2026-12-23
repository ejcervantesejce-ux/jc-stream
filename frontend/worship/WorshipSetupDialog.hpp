#pragma once

#include "WorshipScenes.hpp"

#include <QDialog>

class QComboBox;
class QLineEdit;
class QPushButton;

namespace JCStream {

/** Asks for the camera of each moment and for the address of JC Lyrics. */
class WorshipSetupDialog : public QDialog {
	Q_OBJECT

	std::vector<Camera> cameras;
	std::map<Moment, QComboBox *> selectors;
	QLineEdit *address;
	QPushButton *accept;

public:
	WorshipSetupDialog(QWidget *parent, const WorshipScenes *scenes);

	WorshipScenes::Cameras SelectedCameras() const;
	QUrl Address() const;
};

} // namespace JCStream
