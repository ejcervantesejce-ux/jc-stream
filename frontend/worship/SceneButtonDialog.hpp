#pragma once

#include "SceneButtons.hpp"
#include "WorshipScenes.hpp"

#include <QDialog>

class QComboBox;
class QLineEdit;

namespace JCStream {

/** Asks what a new button opens: a scene that exists or a camera. */
class SceneButtonDialog : public QDialog {
	Q_OBJECT

	std::vector<SceneButtons::Item> scenes;
	std::vector<Camera> cameras;
	QComboBox *target;
	QLineEdit *label;

public:
	SceneButtonDialog(QWidget *parent, std::vector<SceneButtons::Item> scenes, std::vector<Camera> cameras);

	/** The scene that was chosen, or a null one if it was a camera. */
	OBSSource Scene() const;
	/** Only if no scene was chosen. */
	const Camera &SelectedCamera() const;
	QString Label() const;
};

} // namespace JCStream
