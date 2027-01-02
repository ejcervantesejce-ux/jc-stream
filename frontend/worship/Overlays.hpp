#pragma once

#include "Overlay.hpp"

#include <obs-frontend-api.h>

#include <QObject>
#include <QTimer>

#include <vector>

namespace JCStream {

/**
 * Keeps the list of overlays, which is the same for all the scenes, and shows
 * them: one frame at most, and one of the others over it.
 */
class Overlays : public QObject {
	Q_OBJECT

	std::vector<Overlay> list;
	OverlayStyle style;
	QString title;
	QString frame;
	/** Whether the scene on air leaves room for the frame. */
	bool frameFits = true;
	/** Takes the title off when its time ends. */
	QTimer titleTimer;

	static void FrontendEvent(enum obs_frontend_event event, void *data);

	void Load();
	void Save() const;
	void SceneChanged();
	void ShowTitle(const Overlay &overlay);
	void HideTitle();
	void UpdateFrame();
	/** Draws again what is on screen. */
	void Refresh();

public:
	explicit Overlays(QObject *parent = nullptr);
	~Overlays();

	const std::vector<Overlay> &List() const { return list; }
	const Overlay *Find(const QString &id) const;
	/** Adds it if it has no id. */
	void Update(Overlay overlay);
	void Remove(const QString &id);

	const OverlayStyle &Style() const { return style; }
	void SetStyle(const OverlayStyle &style);

	bool IsShown(const QString &id) const { return !id.isEmpty() && (id == title || id == frame); }
	void Toggle(const QString &id);
	void HideAll();

signals:
	void ListChanged();
	void ShownChanged();
};

} // namespace JCStream
