#pragma once

#include <QString>
#include <QWidget>

#include <map>

class QCheckBox;
class QLabel;
class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace JCStream {

class MultistreamEngine;

/** List of destinations with their status, and the button that starts them all. */
class MultistreamDock : public QWidget {
	Q_OBJECT

	struct Row {
		QWidget *widget;
		QCheckBox *enabled;
		QLabel *status;
		QToolButton *toggle;
		QToolButton *edit;
		QToolButton *remove;
	};

	MultistreamEngine *engine;
	std::map<QString, Row> rows;

	QLabel *empty;
	QVBoxLayout *list;
	QPushButton *add;
	QPushButton *quality;
	QPushButton *rehearse;
	QPushButton *startAll;

	void RebuildList();
	void UpdateStatus();

	void Add();
	void Edit(const QString &id);
	void Remove(const QString &id);
	void EditQuality();

	/** Asks for the key first if the platform needs a new one. */
	void StartOne(const QString &id);
	void ShowReport();

public:
	MultistreamDock(QWidget *parent, MultistreamEngine *engine);

	/** @param askForKeys otherwise the ones without a key do not start */
	void StartOrStopAll(bool askForKeys = true);
	void StartOrStopRehearsal();
	/** Leaves only what does not have a button in the top bar. */
	void UseInStudio();
};

} // namespace JCStream
