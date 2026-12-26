#pragma once

#include "SceneButtons.hpp"

#include <QWidget>

class QVBoxLayout;

namespace JCStream {

class SceneButton;
class WorshipScenes;

/** The buttons that the person has added to the panel of the service. */
class SceneButtonsPanel : public QWidget {
	Q_OBJECT

	struct Row {
		QString uuid;
		SceneButton *button;
	};

	WorshipScenes *worship;
	SceneButtons scenes;
	std::vector<Row> rows;
	QVBoxLayout *list;

	void RebuildList();
	void UpdateCurrent();

	void AddReady();
	void AddOther();
	void Edit(const QString &uuid);
	void Rename(const QString &uuid);
	void Remove(const QString &uuid);

public:
	SceneButtonsPanel(QWidget *parent, WorshipScenes *worship);

	SceneButtons &Scenes() { return scenes; }
};

} // namespace JCStream
