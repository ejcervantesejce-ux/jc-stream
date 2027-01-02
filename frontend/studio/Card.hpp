#pragma once

#include <QAbstractButton>

namespace JCStream {

/** A scene with its picture. Red while it is on air, golden in the preview. */
class Card : public QAbstractButton {
	Q_OBJECT

public:
	enum class State { Idle, Preview, OnAir };
	/** A row has the picture on the left, and a note has only text. */
	enum class Shape { Tile, Row, Note };

private:
	Shape shape;
	State state = State::Idle;
	QString scene;
	QString detail;
	int key = 0;
	bool overMenu = false;

	QRect MenuArea() const;

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void leaveEvent(QEvent *event) override;
	void contextMenuEvent(QContextMenuEvent *event) override;

public:
	explicit Card(QWidget *parent, Shape shape = Shape::Tile);

	/** By its id, because keeping the scene would stop it from closing. */
	void SetScene(const QString &uuid);
	void SetState(State state);
	/** While nothing is being streamed, what would be on air is not red. For all the cards. */
	static void SetLive(bool live);
	/** The second line, only for the notes. */
	void SetDetail(const QString &text);
	/** The number that shows the scene, or 0. */
	void SetKey(int key);

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override { return QSize(100, sizeHint().height()); }
	bool hasHeightForWidth() const override { return shape == Shape::Tile; }
	int heightForWidth(int width) const override;

signals:
	void MenuRequested(const QPoint &position);
};

} // namespace JCStream
