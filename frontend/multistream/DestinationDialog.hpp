#pragma once

#include "Destinations.hpp"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace JCStream {

class DestinationDialog : public QDialog {
	Q_OBJECT

	Destination destination;
	/** Name filled in by the dialog, so that it can follow the platform until the user writes one. */
	QString automaticName;

	QComboBox *platform;
	QLineEdit *name;
	QComboBox *format;
	QLabel *help;
	QLineEdit *server;
	QLineEdit *key;
	QPushButton *showKey;
	QPushButton *accept;

	void PlatformChanged(bool resetFields);
	void UpdateAcceptButton();

public:
	/** @param askForKey the dialog was opened because the destination needs a key to start. */
	DestinationDialog(QWidget *parent, const Destination &destination, bool askForKey = false);

	Destination GetDestination() const;
};

} // namespace JCStream
