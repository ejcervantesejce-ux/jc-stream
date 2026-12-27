#pragma once

#include <obs-frontend-api.h>
#include <obs.hpp>

#include <QObject>
#include <QString>
#include <QTimer>

#include <vector>

namespace JCStream {

/** A name and a line of detail that appear over the picture for some seconds. */
struct LowerThird {
	QString id;
	QString name;
	QString detail;
	/** A class of lower-third.html. */
	QString style = "diagonal";
	QString color = "#2bdccb";
	bool top = false;
	/** 0 if it stays until someone takes it off. */
	int seconds = 8;
};

/**
 * Keeps the list of lower thirds and shows one of them at a time.
 *
 * All of them share one web page source, which goes on top of the scene that is
 * on air. It has a twin for the vertical canvas. The source is recognized by a
 * mark in its private settings, so it can be renamed and moved.
 */
class LowerThirds : public QObject {
	Q_OBJECT

	std::vector<LowerThird> list;
	QString shown;
	/** Waits for the previous one to leave. */
	QString next;
	/** Ends the time on screen. */
	QTimer offTimer;
	/** Ends the animation of the one that leaves. */
	QTimer leaveTimer;
	OBSSource vertical;

	static void FrontendEvent(enum obs_frontend_event event, void *data);

	void Load();
	void Save() const;
	void Open(const LowerThird &lowerThird);
	void Left();
	void SetPage(const QString &url);
	/** Forgets what was on screen, without animation. */
	void Reset();

public:
	explicit LowerThirds(QObject *parent = nullptr);
	~LowerThirds();

	/** Whether this build can show web pages. */
	static bool Supported();

	const std::vector<LowerThird> &List() const { return list; }
	const LowerThird *Find(const QString &id) const;
	/** Adds it if it has no id. */
	void Update(LowerThird lowerThird);
	void Remove(const QString &id);

	/** Id of the one that is on screen or about to be, or empty. */
	QString Shown() const { return next.isEmpty() ? shown : next; }
	void Show(const QString &id);
	void Hide();

signals:
	void ListChanged();
	void ShownChanged();
};

} // namespace JCStream
