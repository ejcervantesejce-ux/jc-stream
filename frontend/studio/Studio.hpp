#pragma once

#include "Review.hpp"

#include <obs-frontend-api.h>
#include <util/platform.h>

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QWidget>

#include <map>
#include <memory>
#include <vector>

class OBSBasic;
class QBoxLayout;
class QButtonGroup;
class QDockWidget;
class QFrame;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QStackedWidget;

namespace JCStream {

class MasterAudio;
class MultistreamDock;
class MultistreamEngine;
class OverlaysDock;
class PlatformsPanel;
class SceneButtonsPanel;
class ScenesPanel;
class SoundPanel;
class Stage;
class VerticalDock;
class WorshipDock;

/**
 * The interface of JC Stream: everything in one window, with a bar on the left
 * that changes the panel below the picture. The simple mode shows what is on
 * air, and the complete one is the studio mode of OBS.
 *
 * It uses the preview, the sources and the mixer of OBS, which go back to their
 * place when this is destroyed. The classic interface does not create it.
 */
class Studio : public QWidget {
	Q_OBJECT

	enum class Page { Moments, Overlays, Countdown, Ready, Cameras, Lyrics, Sound, Platforms };

	/** Something that belongs to a dock, and goes back to it. */
	struct Borrowed {
		QPointer<QDockWidget> dock;
		QPointer<QWidget> widget;
	};

	OBSBasic *main;
	MultistreamEngine *engine;
	MasterAudio *master;
	std::vector<Borrowed> borrowed;
	bool complete = false;
	bool arranging = false;

	std::map<Page, QPushButton *> navigation;
	QButtonGroup *pagesGroup;

	QPushButton *collection;
	QPushButton *simpleMode;
	QPushButton *completeMode;
	QPushButton *review;
	QPushButton *live;
	QPushButton *rehearse;
	QPushButton *record;
	QPushButton *stream;

	QWidget *middle;
	Stage *stage;
	QWidget *sendPanel = nullptr;
	QPushButton *cut = nullptr;
	QPushButton *fade = nullptr;
	QPushButton *black = nullptr;
	QWidget *actions;
	QPushButton *waiting;
	QPushButton *mute;
	QPushButton *arrange;
	QFrame *pagePanel;
	QStackedWidget *pages;
	/** The page of the moments has another one for the complete mode. */
	QStackedWidget *momentsStack;
	QLabel *contentTitle;
	QWidget *side;
	QBoxLayout *sideLayout;
	QHBoxLayout *middleRow;
	QHBoxLayout *bottomRow;

	WorshipDock *worship;
	OverlaysDock *overlays;
	VerticalDock *vertical;
	MultistreamDock *multistream;
	ScenesPanel *scenes;
	SoundPanel *sound;
	QLabel *countdownState;
	SceneButtonsPanel *countdowns;
	SceneButtonsPanel *ready;

	QLabel *health;
	QLabel *message;
	QLabel *processor;
	QLabel *internet;
	QLabel *disk;
	QPushButton *delay;

	QTimer statusTimer;
	QTimer reviewTimer;
	QTimer messageTimer;
	QElapsedTimer recordTime;
	int diskCountdown = 0;
	/** Its own: the one of the window is read by others too. */
	std::unique_ptr<os_cpu_usage_info_t, decltype(&os_cpu_usage_info_destroy)> processorUsage{
		os_cpu_usage_info_start(), os_cpu_usage_info_destroy};
	QElapsedTimer processorRead;
	/** Problems found by the last review. */
	int problems = 0;
	QString countdownText;
	/** The scene to go back to after the waiting one. */
	QString beforeWaiting;

	QWidget *CreateSidebar();
	QWidget *CreateTopBar();
	QWidget *CreateActions();
	void CreatePages();
	QWidget *CreateSendPanel();
	QWidget *CreateFooter();
	void CreateShortcuts();
	void HideClassicParts();
	QWidget *Borrow(QDockWidget *dock);

	void Open(Page page);
	/** Follows the studio mode of OBS. */
	void UpdateMode();
	void SetArranging(bool on);
	void Arrange();
	void UpdateTransition();
	void ChooseTransition(const char *id, int milliseconds);
	void UpdateSceneNames();
	void UpdateStatus();
	void UpdateReview();
	void UpdateRecord();
	void ShowMessage(const QString &text);

	bool IsLive() const;
	std::vector<ReviewItem> Check() const;
	void OpenReview();
	void Fix(const ReviewItem &item);
	void StartOrStop();
	void ToggleWaiting();
	void ToggleMute();
	void PutOnAir(obs_source_t *scene);
	void EditPlatform(const QString &platform, const QString &destination);
	void ShowSceneMenu(const QString &name);

	static void FrontendEvent(enum obs_frontend_event event, void *data);
	void HandleEvent(enum obs_frontend_event event);

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;

public:
	Studio(OBSBasic *main, MultistreamEngine *engine, MasterAudio *master, MultistreamDock *multistream);
	~Studio();

	/** The docks that are not part of this interface can be used next to it. */
	void RestoreDocks();
	void ResetDocks();

	static bool IsEnabled();
	/** Asks to restart, because the change needs it. */
	static void Choose(OBSBasic *main, bool classic);
	static void SetClassic(bool classic);
	static const char *DockStateKey();
};

} // namespace JCStream
