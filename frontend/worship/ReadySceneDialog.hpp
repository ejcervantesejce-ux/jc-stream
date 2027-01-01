#pragma once

#include "ReadyScene.hpp"

#include <QDialog>
#include <QTimer>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSlider;

namespace JCStream {

class ColorButton;
class PictureField;

/** Changes the texts, colors and pictures of a ready-made scene, with a preview of both formats. */
class ReadySceneDialog : public QDialog {
	Q_OBJECT

	ReadyScene scene;
	QTimer previewTimer;

	QLineEdit *name;
	QLineEdit *title;
	QPlainTextEdit *detail;
	ColorButton *background;
	ColorButton *ornament;
	PictureField *picture;
	PictureField *logo;
	QComboBox *logoPlace;
	QSlider *logoSize;
	QCheckBox *logoForAll;
	QLabel *horizontal;
	QLabel *vertical;

	void UpdatePreview();

public:
	ReadySceneDialog(QWidget *parent, const QString &name, const ReadyScene &scene);

	QString Name() const;
	ReadyScene Get() const;
	bool LogoForAll() const;
};

} // namespace JCStream
