#pragma once

#include <QColor>
#include <QPushButton>
#include <QWidget>

class QLabel;
class QToolButton;

namespace JCStream {

/** Shows a color, and a click changes it. */
class ColorButton : public QPushButton {
	Q_OBJECT

	QColor color;

public:
	ColorButton(QWidget *parent, const QColor &color, const QString &title);

	QColor Color() const { return color; }
	/** Does not emit Changed. */
	void SetColor(const QColor &color);

signals:
	void Changed();
};

/** The name of a picture, with buttons to choose another one or none. */
class PictureField : public QWidget {
	Q_OBJECT

	QString path;
	QString empty;
	QLabel *name;
	QToolButton *clear;

	void SetPath(const QString &path);

public:
	/** @param empty what to show when there is no picture */
	PictureField(QWidget *parent, const QString &path, const QString &empty);

	QString Path() const { return path; }

signals:
	void Changed();
};

} // namespace JCStream
