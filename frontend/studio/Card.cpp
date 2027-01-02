#include "Card.hpp"
#include "Look.hpp"
#include "Thumbnails.hpp"

#include <OBSApp.hpp>

#include <QApplication>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "moc_Card.cpp"

namespace JCStream {

namespace {

constexpr int captionHeight = 32;
constexpr int rowHeight = 42;
constexpr int noteHeight = 52;
constexpr double radius = 9.0;

bool isLive = false;

QFont Small(const QWidget *widget, int pixels, bool bold)
{
	QFont font = widget->font();
	font.setPixelSize(pixels);
	font.setBold(bold);
	return font;
}

} // namespace

Card::Card(QWidget *parent, Shape shape_) : QAbstractButton(parent), shape(shape_)
{
	setMouseTracking(true);
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::TabFocus);
	/* Fixed would keep the height of the hint when the card is wider. */
	QSizePolicy policy(QSizePolicy::Expanding, shape == Shape::Tile ? QSizePolicy::Preferred : QSizePolicy::Fixed);
	policy.setHeightForWidth(shape == Shape::Tile);
	setSizePolicy(policy);

	connect(&Thumbnails::Get(), &Thumbnails::Changed, this, [this](const QString &changed) {
		if (changed == scene) {
			update();
		}
	});
}

void Card::SetScene(const QString &uuid)
{
	scene = uuid;
	update();
}

void Card::SetState(State newState)
{
	if (state != newState) {
		state = newState;
		update();
	}
}

void Card::SetLive(bool live)
{
	if (isLive == live) {
		return;
	}
	isLive = live;
	for (QWidget *widget : QApplication::allWidgets()) {
		if (auto card = qobject_cast<Card *>(widget)) {
			card->update();
		}
	}
}

void Card::SetDetail(const QString &text)
{
	detail = text;
	update();
}

void Card::SetKey(int newKey)
{
	key = newKey;
	update();
}

QSize Card::sizeHint() const
{
	return QSize(shape == Shape::Row ? 180 : 160, heightForWidth(160));
}

int Card::heightForWidth(int width) const
{
	switch (shape) {
	case Shape::Row:
		return rowHeight;
	case Shape::Note:
		return noteHeight;
	case Shape::Tile:
		break;
	}
	return width * 9 / 16 + captionHeight;
}

QRect Card::MenuArea() const
{
	const int height = shape == Shape::Tile ? captionHeight : this->height();
	return QRect(width() - 30, this->height() - height, 28, height);
}

void Card::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

	const QRectF whole = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath outline;
	outline.addRoundedRect(whole, radius, radius);

	QColor background = shape == Shape::Row ? Look::panel : Look::raised;
	QColor border;
	const bool onAir = state == State::OnAir && isLive;
	if (onAir) {
		background = Look::airDark;
		border = Look::air;
	} else if (state == State::OnAir && shape == Shape::Row) {
		/* The golden one is the preview. */
		background = Look::raised;
		border = Look::muted;
	} else if (state == State::OnAir) {
		background = Look::goldDark;
		border = Look::gold;
	} else if (state == State::Preview) {
		background = Look::goldDark;
		border = Look::gold;
	} else if (underMouse() || hasFocus()) {
		border = hasFocus() ? Look::gold : Look::line;
		background = Look::raised;
	}
	painter.fillPath(outline, background);

	QRectF picture(0, 0, width(), width() * 9.0 / 16.0);
	QRectF caption(12, picture.bottom(), width() - 24, captionHeight);
	if (shape == Shape::Row) {
		picture = QRectF(6, 6, (rowHeight - 12) * 16.0 / 9.0, rowHeight - 12);
		caption = QRectF(picture.right() + 10, 0, width() - picture.right() - 42, rowHeight);
	} else if (shape == Shape::Note) {
		caption = QRectF(12, 0, width() - 44, height());
	}

	if (shape != Shape::Note) {
		painter.save();
		if (shape == Shape::Row) {
			QPainterPath clip;
			clip.addRoundedRect(picture, 4, 4);
			painter.setClipPath(clip);
		} else {
			painter.setClipPath(outline);
		}
		painter.fillRect(picture, Qt::black);
		const QPixmap thumbnail = Thumbnails::Get().Picture(scene);
		if (!thumbnail.isNull()) {
			/* Fills the frame, for the canvases that are not 16:9. */
			QSizeF size = thumbnail.size();
			size.scale(picture.size(), Qt::KeepAspectRatioByExpanding);
			const QRectF target(picture.center() - QPointF(size.width() / 2, size.height() / 2), size);
			painter.drawPixmap(target, thumbnail, thumbnail.rect());
		}
		painter.restore();
	}

	if (onAir && shape == Shape::Tile) {
		const QString text = QTStr("JCStream.Studio.OnAir");
		painter.setFont(Small(this, 11, true));
		const int width = painter.fontMetrics().horizontalAdvance(text) + 18;
		const QRectF pill(8, 8, width, 20);
		painter.setPen(Qt::NoPen);
		painter.setBrush(Look::air);
		painter.drawRoundedRect(pill, 10, 10);
		painter.setPen(Qt::white);
		painter.drawText(pill, Qt::AlignCenter, text);
	}

	int right = 22;
	if (key > 0) {
		painter.setFont(Small(this, 11, true));
		const QRectF badge(caption.right() - 38, caption.center().y() - 9, 20, 18);
		painter.setPen(QColor("#4a4336"));
		painter.setBrush(Qt::NoBrush);
		painter.drawRoundedRect(badge, 5, 5);
		painter.setPen(Look::muted);
		painter.drawText(badge, Qt::AlignCenter, QString::number(key));
		right = 46;
	}

	const QRect menu = MenuArea();
	painter.drawPixmap(QPointF(menu.center().x() - 7, menu.center().y() - 7),
			   Look::Pixmap(shape == Shape::Note ? "pencil" : "ellipsis", overMenu ? Look::text : Look::muted, 16, devicePixelRatioF()));

	painter.setFont(Small(this, 13, true));
	painter.setPen(Look::text);
	QRectF name = caption.adjusted(0, 0, shape == Shape::Tile ? -right : 0, 0);
	QString below = detail;
	if (shape == Shape::Row && state != State::Idle) {
		below = QTStr(onAir                   ? "JCStream.Studio.OnAir"
			      : state == State::OnAir ? "JCStream.Studio.WillLook"
						      : "JCStream.Studio.InPreview");
	}
	if (!below.isEmpty()) {
		const double middle = height() / 2.0 + 1;
		name = QRectF(name.left(), middle - 18, name.width(), 18);
		const QRectF second(name.left(), middle, name.width(), 16);
		painter.save();
		painter.setFont(Small(this, 11, false));
		painter.setPen(Look::muted);
		painter.drawText(second, Qt::AlignVCenter | Qt::AlignLeft,
				 painter.fontMetrics().elidedText(below, Qt::ElideRight, (int)second.width()));
		painter.restore();
	}
	painter.drawText(name, Qt::AlignVCenter | Qt::AlignLeft,
			 painter.fontMetrics().elidedText(text(), Qt::ElideRight, (int)name.width()));

	if (border.isValid()) {
		painter.setBrush(Qt::NoBrush);
		painter.setPen(QPen(border, state == State::OnAir ? 2.5 : 1.5));
		painter.drawPath(outline);
	}
}

void Card::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton && MenuArea().contains(event->position().toPoint())) {
		emit MenuRequested(mapToGlobal(MenuArea().bottomLeft()));
		return;
	}
	QAbstractButton::mousePressEvent(event);
}

void Card::mouseMoveEvent(QMouseEvent *event)
{
	const bool over = MenuArea().contains(event->position().toPoint());
	if (over != overMenu) {
		overMenu = over;
		update();
	}
	QAbstractButton::mouseMoveEvent(event);
}

void Card::leaveEvent(QEvent *event)
{
	overMenu = false;
	QAbstractButton::leaveEvent(event);
}

void Card::contextMenuEvent(QContextMenuEvent *event)
{
	emit MenuRequested(event->globalPos());
}

} // namespace JCStream
