#pragma once

#include "SceneButtons.hpp"

#include <QWidget>

class QLayout;
class QPushButton;

namespace JCStream {

class SceneButton;
class WorshipScenes;

/** The buttons that the person has added to the panel of the service. */
class SceneButtonsPanel : public QWidget {
	Q_OBJECT

public:
	enum class Show { Everything, Countdowns, Ready };

private:
	struct Row {
		QString uuid;
		SceneButton *button;
	};

	WorshipScenes *worship;
	SceneButtons &scenes;
	Show show;
	std::vector<Row> rows;
	QLayout *list;
	QPushButton *add;
	bool cards;

	void RebuildList();
	void UpdateCurrent();

	void AddReady();
	void AddOther();
	/** Asks for the video, for a new scene or for the one with the id. */
	void SetUpCountdown(const QString &uuid);
	void Edit(const QString &uuid);
	void Rename(const QString &uuid);
	void Remove(const QString &uuid);

public:
	/** @param list where the cards go, or null for a column of buttons of its own. */
	SceneButtonsPanel(QWidget *parent, WorshipScenes *worship, SceneButtons &scenes, Show show = Show::Everything,
			  QLayout *list = nullptr);

	/** The button that adds scenes, so that it can be somewhere else. */
	QPushButton *AddButton() const { return add; }
	bool IsEmpty() const { return rows.empty(); }
	void ShowNumber(int index);

signals:
	void Rebuilt();
};

} // namespace JCStream
