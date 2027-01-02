#pragma once

#include <QPointer>
#include <QWidget>

class QLabel;
class QPushButton;

namespace JCStream {

class VerticalDock;

/** The pictures: what is on air, the vertical version and, in the complete mode, the preview. */
class Stage : public QWidget {
	Q_OBJECT

	QWidget *horizontal;
	VerticalDock *vertical;
	/** Only in the complete mode. OBS destroys the picture when it leaves that mode. */
	QPointer<QWidget> program;
	QWidget *send = nullptr;

	QWidget *horizontalHeader;
	QWidget *programHeader;
	QLabel *pill;
	QLabel *horizontalText;
	QLabel *programPill;
	QLabel *programText;
	QPushButton *verticalText;
	bool live = false;

	QRect horizontalRect;
	QRect programRect;
	QRect verticalRect;

	void Arrange();
	void PlacePictures();

protected:
	bool event(QEvent *event) override;
	bool eventFilter(QObject *object, QEvent *event) override;
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

public:
	/** @param horizontal the preview of OBS, which has to go back to its place at the end */
	Stage(QWidget *parent, QWidget *horizontal, VerticalDock *vertical);

	/** Both null to go back to the simple mode. */
	void SetProgram(QWidget *program, QWidget *send);
	void SetLive(bool live);
	void SetVerticalText(const QString &text);
	void SetSceneNames(const QString &preview, const QString &program);

	/** The height that fills the width. */
	int HeightFor(int width) const;
};

} // namespace JCStream
