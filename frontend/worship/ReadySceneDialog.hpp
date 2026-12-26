#pragma once

#include "ReadyScene.hpp"

#include <QDialog>
#include <QTimer>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QToolButton;

namespace JCStream {

/** Changes the texts, colors and pictures of a ready-made scene, with a preview of both formats. */
class ReadySceneDialog : public QDialog {
	Q_OBJECT

	ReadyScene scene;
	QTimer previewTimer;

	struct PictureRow {
		QLabel *name;
		QToolButton *clear;
	};

	QLineEdit *name;
	QLineEdit *title;
	QPlainTextEdit *detail;
	QPushButton *background;
	QPushButton *ornament;
	PictureRow picture;
	PictureRow logo;
	QComboBox *logoPlace;
	QSlider *logoSize;
	QCheckBox *logoForAll;
	QLabel *horizontal;
	QLabel *vertical;

	QPushButton *AddColor(QColor &color, const char *title);
	PictureRow AddPicture(QFormLayout *form, const char *title, const char *empty, QString &path);
	void UpdatePictures();
	void UpdatePreview();

public:
	ReadySceneDialog(QWidget *parent, const QString &name, const ReadyScene &scene);

	QString Name() const;
	ReadyScene Get() const;
	bool LogoForAll() const;
};

} // namespace JCStream
