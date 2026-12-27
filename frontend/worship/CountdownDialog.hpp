#pragma once

#include "SceneButtons.hpp"
#include "WorshipScenes.hpp"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace JCStream {

/** Asks for the video of a countdown and what goes on air when it ends. */
class CountdownDialog : public QDialog {
	Q_OBJECT

	std::vector<SceneButtons::Item> scenes;
	std::vector<Camera> cameras;
	QString path;

	QLabel *video;
	QComboBox *next;
	QLineEdit *label;
	QPushButton *accept;

	void ChooseVideo();
	void UpdateVideo();

public:
	/** @param selected id of the scene that is chosen at first */
	CountdownDialog(QWidget *parent, const QString &label, const QString &path, const QString &selected,
			std::vector<SceneButtons::Item> scenes, std::vector<Camera> cameras);

	QString Video() const { return path; }
	QString Label() const;
	/** The scene that was chosen, or a null one if it was a camera. */
	OBSSource Next() const;
	/** Only if no scene was chosen. */
	const Camera &SelectedCamera() const;
};

} // namespace JCStream
