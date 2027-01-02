#pragma once

#include <QDialog>

#include <map>

class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;

namespace JCStream {

class MultistreamEngine;

/** Chooses the platform with big cards and asks only for what that platform needs. */
class PlatformDialog : public QDialog {
	Q_OBJECT

	MultistreamEngine *engine;
	QString platform;
	/** The one that is being changed, or empty for a new one. */
	QString destination;

	std::map<QString, QPushButton *> cards;
	QWidget *form;
	QLabel *noteTitle;
	QLabel *noteText;
	QPushButton *openPage;
	QPushButton *noKey;
	QLabel *keyLabel;
	QLineEdit *key;
	QPushButton *showKey;
	QWidget *serverRow;
	QLineEdit *server;
	QLabel *serverHelp;
	QLabel *problem;
	QPushButton *save;

	void Choose(const QString &platform, const QString &destination);
	void UpdateSave();
	void Fit();
	void Save();
	void OpenAll();

public:
	PlatformDialog(QWidget *parent, MultistreamEngine *engine, const QString &platform, const QString &destination);
};

} // namespace JCStream
