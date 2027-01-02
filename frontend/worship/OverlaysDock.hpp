#pragma once

#include "Overlays.hpp"

#include <QWidget>

#include <map>

class QScrollArea;
class QLayout;

namespace JCStream {

class SceneButton;

/** One button for each overlay: a click shows it and another one takes it off. */
class OverlaysDock : public QWidget {
	Q_OBJECT

	Overlays overlays;
	std::map<QString, SceneButton *> buttons;
	QScrollArea *scroll;
	QLayout *rows;
	bool cards;

	void UpdateList();
	void UpdateShown();

	void Toggle(const QString &id);
	void Add();
	void Edit(const QString &id);
	void Remove(const QString &id);
	void ChangeStyle();

public:
	/** @param cards side by side, for the wide panel of the studio. */
	explicit OverlaysDock(QWidget *parent, bool cards = false);

	void HideAll() { overlays.HideAll(); }
};

} // namespace JCStream
