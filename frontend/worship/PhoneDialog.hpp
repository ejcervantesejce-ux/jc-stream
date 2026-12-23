#pragma once

#include "PhoneCamera.hpp"

#include <QDialog>
#include <QTcpServer>
#include <QTimer>

class QComboBox;
class QLabel;
class QTcpSocket;

namespace JCStream {

/**
 * Explains how to connect a phone. While it is open, the phone can download the
 * settings of Blackmagic Camera from this computer, with a QR code.
 */
class PhoneDialog : public QDialog {
	Q_OBJECT

	QTcpServer server;
	QTimer timer;
	PhoneCamera::Monitor monitor;
	QHostAddress address;

	QComboBox *phones;
	QLabel *code;
	QLabel *link;
	QLabel *state;

	int Phone() const;
	void Accept();
	void Answer(QTcpSocket *socket);
	void UpdateCode();
	void UpdateState();

public:
	explicit PhoneDialog(QWidget *parent);
};

} // namespace JCStream
