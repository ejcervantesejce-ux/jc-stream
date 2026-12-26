#pragma once

#include "RehearsalReport.hpp"

#include <obs.hpp>

#include <QDialog>

#include <atomic>

class OBSQTDisplay;
class QLabel;
class QPushButton;
class QTabBar;

namespace JCStream {

class MultistreamEngine;

/** Plays what each platform would have received and explains what to improve. */
class RehearsalDialog : public QDialog {
	Q_OBJECT

	struct View {
		QString platform;
		bool vertical;
	};

	MultistreamEngine *engine;
	Report report;
	std::vector<View> views;
	bool again = false;

	OBSSourceAutoRelease horizontal;
	OBSSourceAutoRelease vertical;
	/** The one that is playing. Read by the graphics thread. */
	std::atomic<obs_source_t *> playing = nullptr;

	OBSQTDisplay *display = nullptr;
	QTabBar *tabs = nullptr;
	QLabel *note = nullptr;

	static void Draw(void *data, uint32_t cx, uint32_t cy);

	QWidget *CreatePlayer();
	QWidget *CreateFindings();
	QWidget *CreateSuggestion();
	void ShowView(int index);
	void Play(obs_source_t *source);

public:
	RehearsalDialog(QWidget *parent, MultistreamEngine *engine);
	~RehearsalDialog();

	bool RehearseAgain() const { return again; }
};

} // namespace JCStream
