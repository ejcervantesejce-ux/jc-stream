#include "Overlay.hpp"
#include "Drawing.hpp"

#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace JCStream {

namespace {

/** The canvas, with the lengths of a 1080p picture. */
struct Canvas {
	QPainter &painter;
	QSizeF size;
	double unit;
	const OverlayStyle &style;

	bool Vertical() const { return size.height() > size.width(); }
	QColor Ink() const { return InkOn(style.background); }
	QPen Line(double width, double alpha = 1.0) const
	{
		QPen pen(WithAlpha(style.ornament, alpha), width * unit);
		pen.setJoinStyle(Qt::MiterJoin);
		pen.setCapStyle(Qt::FlatCap);
		return pen;
	}
};

struct Text {
	QString text;
	QFont font;
	QSizeF size;
};

/** The title and the detail, one above the other. */
struct TextBlock {
	Text title;
	Text detail;
	double gap = 0;

	QSizeF Size() const
	{
		return {std::max(title.size.width(), detail.size.width()),
			title.size.height() + gap + detail.size.height()};
	}
};

Text Measure(const QString &text, QFont font, double pixels, double maxWidth, int maxLines, bool &fits)
{
	Text result{text, font, {}};
	if (text.isEmpty()) {
		return result;
	}
	result.font.setPixelSize(std::max(1, (int)std::lround(pixels)));
	const QFontMetricsF metrics(result.font);
	const QRectF rect = metrics.boundingRect(QRectF(0, 0, maxWidth, 100000), Qt::TextWordWrap, text);
	fits = fits && rect.width() <= maxWidth + 1 && rect.height() <= metrics.lineSpacing() * (maxLines + 0.5);
	result.size = QSizeF(std::ceil(rect.width()) + 2, rect.height());
	return result;
}

/** A long text first gets smaller, and then takes two lines. */
TextBlock Measure(const Canvas &canvas, const Overlay &overlay, double titlePixels, double detailPixels,
		  double maxWidth)
{
	const struct {
		int lines;
		double from;
		double to;
	} attempts[] = {{1, 1.0, 0.7}, {2, 0.9, 0.35}};

	TextBlock block;
	for (const auto &attempt : attempts) {
		for (double scale = attempt.from; scale >= attempt.to; scale -= 0.04) {
			bool fits = true;
			block.title = Measure(overlay.title.trimmed(), TitleFont(), titlePixels * canvas.unit * scale,
					      maxWidth, attempt.lines, fits);
			block.detail = Measure(overlay.detail.trimmed(), DetailFont(),
					       detailPixels * canvas.unit * scale, maxWidth, attempt.lines, fits);
			block.gap = block.title.text.isEmpty() || block.detail.text.isEmpty() ? 0 : 6 * canvas.unit;
			if (fits) {
				return block;
			}
		}
	}
	return block;
}

void DrawText(const Canvas &canvas, const Text &text, const QRectF &rect, Qt::Alignment align, const QColor &color,
	      bool shadow)
{
	if (text.text.isEmpty()) {
		return;
	}
	const int flags = align | Qt::AlignTop | Qt::TextWordWrap | Qt::TextDontClip;
	canvas.painter.setFont(text.font);
	if (shadow) {
		/* Where the background is almost transparent, the picture can be of any color. */
		canvas.painter.setPen(WithAlpha(IsLight(color) ? Qt::black : Qt::white, 0.45));
		canvas.painter.drawText(rect.translated(0, 2 * canvas.unit), flags, text.text);
	}
	canvas.painter.setPen(color);
	canvas.painter.drawText(rect, flags, text.text);
}

/** A rectangle whose corners turn inwards, like the ones of a diploma. */
QPainterPath Notched(const QRectF &r, double notch)
{
	const double d = notch * 2;
	QPainterPath path(QPointF(r.left() + notch, r.top()));
	path.lineTo(r.right() - notch, r.top());
	path.arcTo(QRectF(r.right() - notch, r.top() - notch, d, d), 180, 90);
	path.lineTo(r.right(), r.bottom() - notch);
	path.arcTo(QRectF(r.right() - notch, r.bottom() - notch, d, d), 90, 90);
	path.lineTo(r.left() + notch, r.bottom());
	path.arcTo(QRectF(r.left() - notch, r.bottom() - notch, d, d), 0, 90);
	path.lineTo(r.left(), r.top() + notch);
	path.arcTo(QRectF(r.left() - notch, r.top() - notch, d, d), 270, 90);
	path.closeSubpath();
	return path;
}

/** Transparent at one end, or at both. */
QLinearGradient Fade(const QRectF &rect, const QColor &color, double alpha, bool bothSides)
{
	QLinearGradient fade(rect.topLeft(), rect.topRight());
	fade.setColorAt(0.0, WithAlpha(color, bothSides ? 0.0 : alpha));
	if (bothSides) {
		fade.setColorAt(0.22, WithAlpha(color, alpha));
		fade.setColorAt(0.78, WithAlpha(color, alpha));
	} else {
		fade.setColorAt(0.6, WithAlpha(color, alpha * 0.9));
	}
	fade.setColorAt(1.0, WithAlpha(color, 0.0));
	return fade;
}

QImage ReadLogo(const Canvas &canvas)
{
	return WithContrast(ReadPicture(canvas.style.logo, QSize(1200, 1200)), IsLight(canvas.style.background),
			    canvas.Ink());
}

/** The panel behind the text. The third kit has the detail on a strip of the other color. */
void DrawPanel(const Canvas &canvas, const QRectF &rect, bool centered, double stripTop)
{
	QPainter &painter = canvas.painter;
	const double u = canvas.unit;
	const QColor &background = canvas.style.background;

	if (canvas.style.kit == "sober") {
		painter.fillRect(rect, Fade(rect, background, 0.94, centered));
		if (centered) {
			for (double y : {rect.top(), rect.bottom() - 3 * u}) {
				const QRectF line(rect.left(), y, rect.width(), 3 * u);
				painter.fillRect(line, Fade(line, canvas.style.ornament, 1.0, true));
			}
		} else {
			painter.fillRect(QRectF(rect.left(), rect.top(), 7 * u, rect.height()), canvas.style.ornament);
		}
		return;
	}

	if (canvas.style.kit == "light") {
		painter.fillRect(rect, WithAlpha(background, 0.97));
		if (stripTop < rect.bottom()) {
			painter.fillRect(QRectF(QPointF(rect.left(), stripTop), rect.bottomRight()),
					 canvas.style.ornament);
		} else {
			painter.fillRect(QRectF(rect.left(), rect.bottom() - 8 * u, rect.width(), 8 * u),
					 canvas.style.ornament);
		}
		return;
	}

	QLinearGradient shade(rect.topLeft(), rect.bottomLeft());
	shade.setColorAt(0, WithAlpha(Mix(background, Qt::white, 0.07), 0.96));
	shade.setColorAt(1, WithAlpha(Mix(background, Qt::black, 0.16), 0.96));
	painter.fillRect(rect, shade);
	painter.setBrush(Qt::NoBrush);
	painter.setPen(canvas.Line(3));
	painter.drawRect(rect);
	const double inset = 9 * u;
	painter.setPen(canvas.Line(1.5));
	painter.drawPath(Notched(rect.adjusted(inset, inset, -inset, -inset), 13 * u));
}

void DrawPhoto(const Canvas &canvas, const QImage &photo, const QPointF &center, double radius)
{
	QPainter &painter = canvas.painter;
	const double u = canvas.unit;
	const QRectF circle(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius);

	painter.setPen(Qt::NoPen);
	painter.setBrush(canvas.style.background);
	painter.drawEllipse(circle.adjusted(-9 * u, -9 * u, 9 * u, 9 * u));

	QPainterPath clip;
	clip.addEllipse(circle);
	painter.save();
	painter.setClipPath(clip);
	const QSizeF covered = QSizeF(photo.size()).scaled(circle.size(), Qt::KeepAspectRatioByExpanding);
	/* In a portrait, the face is above the center. */
	const QPointF corner(center.x() - covered.width() / 2,
			     circle.top() - (covered.height() - circle.height()) * 0.25);
	painter.drawImage(QRectF(corner, covered), photo);
	painter.restore();

	painter.setBrush(Qt::NoBrush);
	painter.setPen(canvas.Line(4));
	painter.drawEllipse(circle.adjusted(-7 * u, -7 * u, 7 * u, 7 * u));
}

/** The top of the panel. In vertical, away from the buttons of Instagram and TikTok. */
double PanelTop(const Canvas &canvas, bool top, double height)
{
	const double u = canvas.unit;
	if (top) {
		return (canvas.Vertical() ? 320 : 150) * u;
	}
	return canvas.size.height() - (canvas.Vertical() ? canvas.size.height() * 0.25 : 84 * u) - height;
}

void DrawName(const Canvas &canvas, const Overlay &overlay)
{
	const double u = canvas.unit;
	const bool vertical = canvas.Vertical();
	const bool strip = canvas.style.kit == "light";
	const QImage photo = ReadPicture(overlay.photo, QSize(1000, 1000));
	const QImage logo = photo.isNull() ? ReadLogo(canvas) : QImage();

	const double left = (vertical ? 60 : 96) * u;
	const double paddingX = 40 * u;
	const double paddingY = (strip ? 14 : 24) * u;
	const double radius = 104 * u;
	const QSizeF logoSize = logo.isNull() ? QSizeF()
					      : QSizeF(logo.size()).scaled(200 * u, 96 * u, Qt::KeepAspectRatio);

	const double panelLeft = left + (photo.isNull() ? 0 : radius);
	const double textLeft = panelLeft + (!photo.isNull()  ? radius + 34 * u
					     : !logo.isNull() ? paddingX + logoSize.width() + 56 * u
							      : paddingX);
	const double end = canvas.size.width() - (vertical ? 60 : 420) * u;
	const TextBlock text = Measure(canvas, overlay, 72, 44, end - textLeft - paddingX);

	const QSizeF size = text.Size();
	/* The color of the second kit needs room to disappear. */
	const double tail = canvas.style.kit == "sober" ? (vertical ? 0 : 150 * u) : 0;
	double height = size.height() + paddingY * 2 + (strip && text.gap > 0 ? 12 * u : 0);
	height = std::max({height, photo.isNull() ? 0 : 150 * u, logo.isNull() ? 0 : logoSize.height() + 36 * u});
	const double extra = height - size.height();
	const double top = PanelTop(canvas, overlay.top, height);
	const QRectF panel(panelLeft, top, std::max(textLeft + size.width() + paddingX - panelLeft, 420 * u) + tail,
			   height);

	/* With the strip, each text is centered in its own half. */
	const double stripHeight = text.gap > 0 ? text.detail.size.height() + 14 * u : 0;
	const double stripTop = strip && stripHeight > 0 ? panel.bottom() - stripHeight : panel.bottom();
	DrawPanel(canvas, panel, false, stripTop);

	const double titleTop = strip && stripHeight > 0
					? panel.top() + (panel.height() - stripHeight - text.title.size.height()) / 2
					: panel.top() + extra / 2;
	const double detailTop = strip && stripHeight > 0 ? stripTop + 6 * u
							  : titleTop + text.title.size.height() + text.gap;

	if (!photo.isNull()) {
		DrawPhoto(canvas, photo, QPointF(left + radius, panel.center().y()), radius);
	} else if (!logo.isNull()) {
		const double middle = (panel.top() + stripTop) / 2;
		const QSizeF shown =
			strip ? logoSize.scaled(200 * u, stripTop - panel.top() - 16 * u, Qt::KeepAspectRatio)
			      : logoSize;
		canvas.painter.drawImage(QRectF(QPointF(panelLeft + paddingX + (logoSize.width() - shown.width()) / 2,
							middle - shown.height() / 2),
						shown),
					 logo);
		canvas.painter.setPen(canvas.Line(2, 0.8));
		const double x = textLeft - 28 * u;
		canvas.painter.drawLine(QPointF(x, panel.top() + 24 * u),
					QPointF(x, stripTop - (stripTop < panel.bottom() ? 14 : 24) * u));
	}

	const bool shadow = canvas.style.kit == "sober";
	DrawText(canvas, text.title, QRectF(QPointF(textLeft, titleTop), text.title.size), Qt::AlignLeft, canvas.Ink(),
		 shadow);
	const QColor detailColor = strip && stripHeight > 0 ? InkOn(canvas.style.ornament)
							    : Mix(canvas.style.ornament, canvas.Ink(), 0.35);
	DrawText(canvas, text.detail, QRectF(QPointF(textLeft, detailTop), text.detail.size), Qt::AlignLeft,
		 detailColor, shadow);
}

void DrawBanner(const Canvas &canvas, const Overlay &overlay)
{
	const double u = canvas.unit;
	const bool vertical = canvas.Vertical();
	const bool strip = canvas.style.kit == "light";
	const QImage logo = ReadLogo(canvas);

	const double margin = (vertical ? 60 : 96) * u;
	const double width = canvas.size.width() - margin * 2;
	const QSizeF logoSize =
		logo.isNull() ? QSizeF()
			      : QSizeF(logo.size()).scaled((vertical ? 400 : 230) * u, 110 * u, Qt::KeepAspectRatio);
	/* The same at both sides, so the text stays in the center. */
	const double side = (logo.isNull() || vertical ? 60 * u : logoSize.width() + 80 * u);
	/* In vertical there is no room beside the text. */
	const double logoRow = vertical && !logo.isNull() ? logoSize.height() + 14 * u : 0;
	const TextBlock text = Measure(canvas, overlay, 80, 47, width - side * 2);

	const QSizeF size = text.Size();
	const double stripHeight = strip && text.gap > 0 ? text.detail.size.height() + 16 * u : 0;
	double height = size.height() + (strip ? 44 : 52) * u + (stripHeight > 0 ? 6 * u : 0);
	height = std::max(height, logo.isNull() ? 0 : logoSize.height() + 36 * u + stripHeight) + logoRow;
	const QRectF panel(margin, PanelTop(canvas, overlay.top, height), width, height);
	const double stripTop = panel.bottom() - stripHeight;
	DrawPanel(canvas, panel, true, stripTop);

	if (vertical && !logo.isNull()) {
		canvas.painter.drawImage(
			QRectF(QPointF(panel.center().x() - logoSize.width() / 2, panel.top() + (strip ? 18 : 28) * u),
			       logoSize),
			logo);
	} else if (!logo.isNull()) {
		const double inset = (canvas.style.kit == "sober" ? 100 : 44) * u;
		canvas.painter.drawImage(
			QRectF(QPointF(panel.left() + inset, (panel.top() + stripTop) / 2 - logoSize.height() / 2),
			       logoSize),
			logo);
	}

	const double free = panel.height() - logoRow - stripHeight;
	const double titleTop =
		panel.top() + logoRow + (free - (stripHeight > 0 ? text.title.size.height() : size.height())) / 2;
	const double detailTop = stripHeight > 0 ? stripTop + 7 * u : titleTop + text.title.size.height() + text.gap;
	auto centered = [&panel](double top, const QSizeF &size) {
		return QRectF(QPointF(panel.center().x() - size.width() / 2, top), size);
	};
	const bool shadow = canvas.style.kit == "sober";
	DrawText(canvas, text.title, centered(titleTop, text.title.size), Qt::AlignHCenter, canvas.Ink(), shadow);
	const QColor detailColor = stripHeight > 0 ? InkOn(canvas.style.ornament)
						   : Mix(canvas.style.ornament, canvas.Ink(), 0.35);
	DrawText(canvas, text.detail, centered(detailTop, text.detail.size), Qt::AlignHCenter, detailColor, shadow);
}

void DrawFrame(const Canvas &canvas, const Overlay &overlay)
{
	QPainter &painter = canvas.painter;
	const double u = canvas.unit;
	const QRectF whole(QPointF(0, 0), canvas.size);
	auto inset = [&](double distance) {
		return whole.adjusted(distance * u, distance * u, -distance * u, -distance * u);
	};

	painter.setBrush(Qt::NoBrush);
	if (canvas.style.kit == "sober") {
		/* Only the corners. */
		const QRectF r = inset(34);
		const double length = 150 * u;
		for (double width : {7.0, 4.0}) {
			/* A dark line below, because the picture may be as light as the ornament. */
			QPen pen = canvas.Line(width);
			if (width > 4) {
				pen.setColor(WithAlpha(canvas.style.background, 0.7));
			}
			painter.setPen(pen);
			for (double x : {r.left(), r.right()}) {
				for (double y : {r.top(), r.bottom()}) {
					const double dx = x == r.left() ? length : -length;
					const double dy = y == r.top() ? length : -length;
					painter.drawPolyline(
						QPolygonF({QPointF(x + dx, y), QPointF(x, y), QPointF(x, y + dy)}));
				}
			}
		}
	} else if (canvas.style.kit == "light") {
		QPainterPath border;
		border.addRect(whole);
		border.addRect(inset(24));
		painter.fillPath(border, WithAlpha(canvas.style.background, 0.97));
		painter.setPen(canvas.Line(4));
		painter.drawRect(inset(26));
	} else {
		QPainterPath border;
		border.addRect(whole);
		border.addRect(inset(20));
		painter.fillPath(border, WithAlpha(canvas.style.background, 0.96));
		painter.setPen(canvas.Line(4));
		painter.drawRect(inset(22));
		painter.setPen(canvas.Line(2));
		painter.drawPath(Notched(inset(34), 26 * u));
	}

	const double x = (canvas.Vertical() ? 60 : 72) * u;
	const double y = (canvas.Vertical() ? 190 : 62) * u;
	const QImage logo = ReadPicture(canvas.style.logo, QSize(1200, 1200));
	if (!logo.isNull()) {
		const QSizeF size = QSizeF(logo.size()).scaled(240 * u, 110 * u, Qt::KeepAspectRatio);
		painter.drawImage(QRectF(QPointF(whole.right() - x - size.width(), y), size), logo);
	}

	/* A small label, so the bottom stays free for the names. */
	QStringList parts;
	for (const QString &part : {overlay.title.trimmed(), overlay.detail.trimmed()}) {
		if (!part.isEmpty()) {
			parts.append(part);
		}
	}
	if (parts.isEmpty()) {
		return;
	}
	bool fits = false;
	Text text;
	const double maxWidth = whole.width() - 2 * x - (logo.isNull() ? 60 : 340) * u;
	for (double pixels = 36; pixels > 14 && !fits; pixels -= 2) {
		fits = true;
		text = Measure(parts.join(QStringLiteral("  ·  ")), DetailFont(), pixels * u, maxWidth, 1, fits);
	}
	const QRectF label(x, y, text.size.width() + 52 * u, text.size.height() + 18 * u);
	painter.fillRect(label, WithAlpha(canvas.style.background, 0.93));
	painter.fillRect(QRectF(label.left(), label.top(), 6 * u, label.height()), canvas.style.ornament);
	DrawText(canvas, text, QRectF(QPointF(label.left() + 29 * u, label.top() + 9 * u), text.size), Qt::AlignLeft,
		 canvas.Ink(), false);
}

} // namespace

const std::vector<OverlayKit> &OverlayKits()
{
	static const std::vector<OverlayKit> kits = {
		{"classic", "JCStream.Overlays.Kit.Classic", "#14233c", "#cfae6d"},
		{"sober", "JCStream.Overlays.Kit.Sober", "#17191d", "#d2b47a"},
		{"light", "JCStream.Overlays.Kit.Light", "#f6f1e6", "#6b1f2e"},
	};
	return kits;
}

const std::vector<OverlayTemplate> &OverlayTemplates()
{
	using Shape = Overlay::Shape;
#define KEY(name, part) "JCStream.Overlays." name part
	static const std::vector<OverlayTemplate> templates = {
		{KEY("Pastor", ""), "", KEY("Pastor", ".Detail"), Shape::Name, 10},
		{KEY("Pastors", ""), "", KEY("Pastors", ".Detail"), Shape::Name, 10},
		{KEY("Leader", ""), "", KEY("Leader", ".Detail"), Shape::Name, 10},
		{KEY("Topic", ""), "", "", Shape::Name, 15},
		{KEY("Welcome", ""), KEY("Welcome", ".Title"), KEY("Welcome", ".Detail"), Shape::Banner, 15},
		{KEY("Soon", ""), KEY("Soon", ".Title"), KEY("Soon", ".Detail"), Shape::Banner, 0},
		{KEY("Prayer", ""), KEY("Prayer", ".Title"), KEY("Prayer", ".Detail"), Shape::Banner, 0},
		{KEY("Offering", ""), KEY("Offering", ".Title"), KEY("Offering", ".Detail"), Shape::Banner, 0},
		{KEY("Notice", ""), "", "", Shape::Banner, 15},
		{KEY("Farewell", ""), KEY("Farewell", ".Title"), KEY("Farewell", ".Detail"), Shape::Banner, 0},
		{KEY("Frame", ""), KEY("Frame", ".Title"), "", Shape::Frame, 0},
	};
#undef KEY
	return templates;
}

QImage DrawOverlay(const Overlay &overlay, const OverlayStyle &style, const QSize &size)
{
	QImage image(size, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	QPainter painter(&image);
	painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);

	const Canvas canvas{painter, QSizeF(size), std::min(size.width(), size.height()) / 1080.0, style};
	switch (overlay.shape) {
	case Overlay::Shape::Name:
		DrawName(canvas, overlay);
		break;
	case Overlay::Shape::Banner:
		DrawBanner(canvas, overlay);
		break;
	case Overlay::Shape::Frame:
		DrawFrame(canvas, overlay);
		break;
	}
	return image;
}

} // namespace JCStream
