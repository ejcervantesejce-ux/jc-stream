#pragma once

#include "ReadyScene.hpp"

#include <QDialog>

#include <vector>

class QListWidget;
class QPushButton;
class QTabWidget;

namespace JCStream {

/** Shows all the ready-made designs, to add one or more. */
class ReadySceneGallery : public QDialog {
	Q_OBJECT

	QTabWidget *tabs;
	std::vector<QListWidget *> lists;
	QPushButton *accept;

	QListWidget *AddTab(const char *title, bool seasonal);
	void UpdateCount();

public:
	explicit ReadySceneGallery(QWidget *parent);

	std::vector<const ReadySceneDesign *> Selected() const;
};

} // namespace JCStream
