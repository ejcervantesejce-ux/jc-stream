#include "Look.hpp"

#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QFrame>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QSvgRenderer>

#include <map>

namespace JCStream::Look {

void Apply(QWidget *widget)
{
	QFile file(QStringLiteral(":/studio/studio.qss"));
	if (file.open(QFile::ReadOnly)) {
		widget->setStyleSheet(QString::fromUtf8(file.readAll()));
	}
}

QPixmap Pixmap(const QString &name, const QColor &color, int size, qreal ratio)
{
	QPixmap pixmap(QSize(size, size) * ratio);
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);

	QFile file(QStringLiteral(":/studio/icons/%1.svg").arg(name));
	if (!file.open(QFile::ReadOnly)) {
		return pixmap;
	}
	QByteArray svg = file.readAll();
	svg.replace("currentColor", color.name().toLatin1());

	QSvgRenderer renderer(svg);
	QPainter painter(&pixmap);
	renderer.render(&painter, QRectF(0, 0, size, size));
	return pixmap;
}

namespace {

QIcon MakeIcon(const QString &name, const QColor &color, const QColor &checked, QSize canvas)
{
	QIcon icon;
	const QColor faded((color.red() + panel.red()) / 2, (color.green() + panel.green()) / 2,
			   (color.blue() + panel.blue()) / 2);
	const auto add = [&](const QColor &tint, QIcon::Mode mode, QIcon::State state) {
		for (const qreal ratio : {1.0, 2.0}) {
			QPixmap pixmap(canvas * ratio);
			pixmap.setDevicePixelRatio(ratio);
			pixmap.fill(Qt::transparent);
			QPainter painter(&pixmap);
			painter.drawPixmap(0, 0, Pixmap(name, tint, canvas.height(), ratio));
			painter.end();
			icon.addPixmap(pixmap, mode, state);
		}
	};
	add(color, QIcon::Normal, QIcon::Off);
	add(checked.isValid() ? checked : color, QIcon::Normal, QIcon::On);
	add(faded, QIcon::Disabled, QIcon::Off);
	return icon;
}

} // namespace

QIcon Icon(const QString &name, const QColor &color, const QColor &checked)
{
	return MakeIcon(name, color, checked, QSize(24, 24));
}

QIcon TextIcon(const QString &name, const QColor &color, const QColor &checked)
{
	return MakeIcon(name, color, checked, iconWithText);
}

QPixmap PlatformLogo(const QString &platform, int size, qreal ratio)
{
	static const std::map<QString, QColor> colors = {
		{"facebook", "#0866ff"}, {"instagram", "#e4405f"}, {"tiktok", "#000000"},
		{"youtube", "#ff0000"},  {"kick", "#53fc18"},
	};
	const auto color = colors.find(platform);

	QPixmap pixmap(QSize(size, size) * ratio);
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);

	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	/* The outline keeps the black of TikTok visible. */
	painter.setPen(QColor(255, 255, 255, 60));
	painter.setBrush(color == colors.end() ? raised : color->second);
	painter.drawRoundedRect(QRectF(0.5, 0.5, size - 1, size - 1), size * 0.23, size * 0.23);

	const int margin = size * 21 / 100;
	const QRect inside(margin, margin, size - margin * 2, size - margin * 2);
	if (color == colors.end()) {
		painter.drawPixmap(inside.topLeft(), Pixmap("radio", gold, inside.width(), ratio));
	} else {
		QIcon(QStringLiteral(":/res/images/platforms/%1.svg").arg(platform)).paint(&painter, inside);
	}
	return pixmap;
}

void SetKind(QWidget *widget, const char *kind)
{
	if (widget->property("kind").toByteArray() == kind) {
		return;
	}
	widget->setProperty("kind", QString::fromLatin1(kind));
	widget->style()->unpolish(widget);
	widget->style()->polish(widget);
	/* A label only reads its padding again when it gets this. */
	QEvent change(QEvent::StyleChange);
	QApplication::sendEvent(widget, &change);
	widget->updateGeometry();
}

QPushButton *Button(QWidget *parent, const char *kind, const QString &text, const QString &icon)
{
	auto button = new QPushButton(text, parent);
	button->setProperty("kind", QString::fromLatin1(kind));
	button->setCursor(Qt::PointingHandCursor);
	button->setFocusPolicy(Qt::TabFocus);
	button->setIconSize(QSize(16, 16));
	if (!icon.isEmpty()) {
		const bool onLight = qstrcmp(kind, "gold") == 0 || qstrcmp(kind, "send") == 0;
		const QColor color = onLight ? onGold : Look::text;
		if (text.isNull()) {
			button->setIcon(Icon(icon, color));
		} else {
			button->setIcon(TextIcon(icon, color));
			button->setIconSize(iconWithText);
		}
	}
	return button;
}

QPushButton *IconButton(QWidget *parent, const QString &icon, const QString &text)
{
	QPushButton *button = Button(parent, "plain", QString(), icon);
	button->setToolTip(text);
	button->setAccessibleName(text);
	return button;
}

QLabel *Label(QWidget *parent, const char *kind, const QString &text)
{
	auto label = new QLabel(text, parent);
	label->setTextFormat(Qt::PlainText);
	label->setProperty("kind", QString::fromLatin1(kind));
	return label;
}

QFrame *Panel(QWidget *parent)
{
	auto frame = new QFrame(parent);
	frame->setProperty("kind", QStringLiteral("panel"));
	return frame;
}

} // namespace JCStream::Look
