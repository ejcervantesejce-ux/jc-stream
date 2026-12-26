#include "ReadyScene.hpp"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <functional>

namespace JCStream {

namespace {

constexpr double pi = 3.14159265358979323846;

/* The drawings are thin lines of one color, like the engravings of a printed program. */

QPointF Polar(double radius, double degrees)
{
	const double angle = degrees * pi / 180.0;
	return {radius * std::cos(angle), radius * std::sin(angle)};
}

QColor WithAlpha(QColor color, double alpha)
{
	color.setAlphaF((float)alpha);
	return color;
}

QColor Mix(const QColor &a, const QColor &b, double amount)
{
	auto channel = [amount](int from, int to) {
		return (int)std::lround(from + (to - from) * amount);
	};
	return QColor(channel(a.red(), b.red()), channel(a.green(), b.green()), channel(a.blue(), b.blue()));
}

bool IsLight(const QColor &color)
{
	return 0.299 * color.redF() + 0.587 * color.greenF() + 0.114 * color.blueF() > 0.55;
}

/** A leaf that starts at the origin of the painter and points to the right. */
QPainterPath Leaf(double length, double width)
{
	QPainterPath path;
	path.cubicTo(length * 0.3, -width, length * 0.75, -width * 0.7, length, 0);
	path.cubicTo(length * 0.75, width * 0.7, length * 0.3, width, 0, 0);
	return path;
}

/** A branch along the curve, with pairs of leaves. */
void DrawBranch(QPainter &painter, const QPainterPath &curve, int pairs, double leafLength, double leafWidth,
		double opening)
{
	const QBrush brush(painter.pen().color());
	painter.setBrush(Qt::NoBrush);
	painter.drawPath(curve);

	for (int i = 0; i <= pairs; i++) {
		const double t = 0.12 + 0.88 * i / pairs;
		const double scale = 1.0 - 0.45 * i / pairs;
		const QPointF point = curve.pointAtPercent(std::min(t, 1.0));
		const double angle = -curve.angleAtPercent(std::min(t, 0.999));
		const bool last = i == pairs;
		for (double side : {-1.0, 1.0}) {
			painter.save();
			painter.translate(point);
			painter.rotate(angle + (last ? 0 : side * opening));
			painter.fillPath(Leaf(leafLength * scale, leafWidth * scale), brush);
			painter.restore();
			if (last) {
				break;
			}
		}
	}
}

/* Emblems: drawn above the title, in a square from -1 to 1. */

void DrawWheat(QPainter &painter)
{
	for (double side : {-1.0, 0.0, 1.0}) {
		QPainterPath stem(QPointF(side * 0.06, 0.95));
		stem.quadTo(QPointF(side * 0.12, 0.1), QPointF(side * 0.62, side == 0 ? -0.55 : -0.35));
		painter.setBrush(Qt::NoBrush);
		painter.drawPath(stem);

		/* The grains, and the beard of each one. */
		for (int i = 0; i < 7; i++) {
			const double t = 0.52 + 0.075 * i;
			const QPointF point = stem.pointAtPercent(std::min(t, 1.0));
			const double angle = -stem.angleAtPercent(std::min(t, 0.999));
			for (double half : {-1.0, 1.0}) {
				painter.save();
				painter.translate(point);
				painter.rotate(angle + half * 28);
				painter.fillPath(Leaf(0.24, 0.065), painter.pen().color());
				painter.drawLine(QPointF(0.24, 0), QPointF(0.42, half * -0.05));
				painter.restore();
			}
		}
	}
	/* The band of the sheaf. */
	painter.drawLine(QPointF(-0.13, 0.52), QPointF(0.13, 0.52));
	painter.drawLine(QPointF(-0.13, 0.58), QPointF(0.13, 0.58));
}

void DrawSupper(QPainter &painter)
{
	painter.setBrush(Qt::NoBrush);
	painter.save();
	painter.translate(-0.42, 0);

	/* The cup. */
	QPainterPath bowl(QPointF(-0.42, -0.8));
	bowl.cubicTo(QPointF(-0.44, -0.05), QPointF(-0.2, 0.08), QPointF(0, 0.1));
	bowl.cubicTo(QPointF(0.2, 0.08), QPointF(0.44, -0.05), QPointF(0.42, -0.8));
	painter.drawPath(bowl);
	painter.drawEllipse(QRectF(-0.42, -0.88, 0.84, 0.16));
	QPainterPath wine(QPointF(-0.405, -0.5));
	wine.quadTo(QPointF(0, -0.38), QPointF(0.405, -0.5));
	wine.cubicTo(QPointF(0.36, -0.08), QPointF(0.16, 0.03), QPointF(0, 0.04));
	wine.cubicTo(QPointF(-0.16, 0.03), QPointF(-0.36, -0.08), QPointF(-0.405, -0.5));
	painter.fillPath(wine, painter.pen().color());
	QPainterPath foot(QPointF(-0.05, 0.1));
	foot.cubicTo(QPointF(-0.04, 0.6), QPointF(-0.1, 0.74), QPointF(-0.36, 0.86));
	foot.lineTo(QPointF(0.36, 0.86));
	foot.cubicTo(QPointF(0.1, 0.74), QPointF(0.04, 0.6), QPointF(0.05, 0.1));
	painter.drawPath(foot);
	painter.drawEllipse(QRectF(-0.1, 0.28, 0.2, 0.1));
	painter.restore();

	/* The bread. */
	QPainterPath bread(QPointF(0.22, 0.86));
	bread.cubicTo(QPointF(0.06, 0.62), QPointF(0.2, 0.32), QPointF(0.72, 0.32));
	bread.cubicTo(QPointF(1.24, 0.32), QPointF(1.38, 0.62), QPointF(1.22, 0.86));
	bread.closeSubpath();
	painter.drawPath(bread);
	for (double x : {0.46, 0.7, 0.94}) {
		QPainterPath cut(QPointF(x - 0.05, 0.62));
		cut.quadTo(QPointF(x - 0.02, 0.48), QPointF(x + 0.1, 0.42));
		painter.drawPath(cut);
	}
}

void DrawBible(QPainter &painter)
{
	painter.setBrush(Qt::NoBrush);
	for (double side : {-1.0, 1.0}) {
		auto page = [side](double y) {
			QPainterPath path(QPointF(0, y));
			path.cubicTo(QPointF(side * 0.3, y - 0.24), QPointF(side * 0.75, y - 0.2),
				     QPointF(side * 1.15, y - 0.08));
			return path;
		};
		painter.drawPath(page(-0.4));
		painter.drawPath(page(0.6));
		painter.drawPath(page(0.68));
		painter.drawLine(QPointF(side * 1.15, -0.48), QPointF(side * 1.15, 0.6));
		for (int line = 0; line < 6; line++) {
			QPainterPath text(QPointF(side * 0.14, -0.3 + line * 0.14));
			const double y = -0.3 + line * 0.14;
			text.cubicTo(QPointF(side * 0.38, y - 0.16), QPointF(side * 0.72, y - 0.13),
				     QPointF(side * 1.02, y - 0.05));
			painter.drawPath(text);
		}
	}
	painter.drawLine(QPointF(0, -0.4), QPointF(0, 0.68));
}

void DrawClock(QPainter &painter)
{
	painter.setBrush(Qt::NoBrush);
	painter.drawEllipse(QPointF(0, 0), 0.98, 0.98);
	painter.drawEllipse(QPointF(0, 0), 0.9, 0.9);
	const QPen pen = painter.pen();
	for (int minute = 0; minute < 60; minute++) {
		const bool hour = minute % 5 == 0;
		QPen tick = pen;
		tick.setWidthF(pen.widthF() * (hour ? 2.2 : 0.8));
		painter.setPen(tick);
		painter.drawLine(Polar(hour ? 0.68 : 0.78, minute * 6), Polar(0.83, minute * 6));
	}
	painter.setPen(pen);

	/* Midnight. */
	painter.save();
	painter.rotate(-90);
	painter.fillPath(Leaf(0.64, 0.045), pen.color());
	painter.rotate(-2);
	painter.fillPath(Leaf(0.42, 0.075), pen.color());
	painter.restore();
	painter.setBrush(pen.color());
	painter.drawEllipse(QPointF(0, 0), 0.05, 0.05);
}

void DrawRings(QPainter &painter)
{
	for (double side : {-1.0, 1.0}) {
		QPainterPath branch(QPointF(side * 0.15, 0.92));
		branch.quadTo(QPointF(side * 1.2, 0.95), QPointF(side * 1.55, 0.02));
		DrawBranch(painter, branch, 7, 0.3, 0.07, 42);
	}

	painter.setBrush(Qt::NoBrush);
	QPen thin = painter.pen();
	QPen band = thin;
	band.setWidthF(0.1);

	band.setCapStyle(Qt::FlatCap);

	const QRectF left(-0.92, -0.68, 1.12, 1.12);
	const QRectF right(-0.2, -0.68, 1.12, 1.12);
	painter.setPen(band);
	painter.drawEllipse(left);
	painter.drawEllipse(right);
	/* Each ring goes over the other one once, so they are linked. */
	auto over = [&](const QRectF &ring, int angle) {
		QPen gap = band;
		gap.setWidthF(0.17);
		painter.save();
		painter.setCompositionMode(QPainter::CompositionMode_Clear);
		painter.setPen(gap);
		painter.drawArc(ring, (angle - 12) * 16, 24 * 16);
		painter.restore();
		painter.drawArc(ring, (angle - 14) * 16, 28 * 16);
	};
	over(left, -50);
	over(right, 130);
	painter.setPen(thin);
}

void DrawWreath(QPainter &painter)
{
	for (double side : {-1.0, 1.0}) {
		QPainterPath branch(QPointF(side * 0.04, 0.9));
		branch.cubicTo(QPointF(side * 1.05, 0.8), QPointF(side * 1.12, -0.35), QPointF(side * 0.42, -0.86));
		DrawBranch(painter, branch, 12, 0.32, 0.075, 34);
	}
	/* The cross. */
	const QColor color = painter.pen().color();
	painter.fillRect(QRectF(-0.045, -0.46, 0.09, 0.92), color);
	painter.fillRect(QRectF(-0.27, -0.2, 0.54, 0.09), color);
}

void DrawDivider(QPainter &painter)
{
	painter.drawLine(QPointF(-1.3, 0), QPointF(-0.22, 0));
	painter.drawLine(QPointF(0.22, 0), QPointF(1.3, 0));
	QPainterPath diamond(QPointF(0, -0.12));
	diamond.lineTo(QPointF(0.12, 0));
	diamond.lineTo(QPointF(0, 0.12));
	diamond.lineTo(QPointF(-0.12, 0));
	diamond.closeSubpath();
	painter.fillPath(diamond, painter.pen().color());
}

/* Backdrops: drawn around the text, in the rectangle inside the frame. */

struct Backdrop {
	QPainter &painter;
	QRectF area;
	/** The pixels of a 1080p picture. */
	double unit;
	QColor background;
	QColor ornament;
	/** Only the corner drawings need it, to leave the place free. */
	ReadyScene::LogoPlace logoPlace;

	bool Vertical() const { return area.height() > area.width(); }
	void SetPen(double width, double alpha = 1.0) const
	{
		QPen pen(WithAlpha(ornament, alpha), width * unit);
		pen.setCapStyle(Qt::RoundCap);
		pen.setJoinStyle(Qt::RoundJoin);
		painter.setPen(pen);
		painter.setBrush(Qt::NoBrush);
	}
};

void DrawSunrise(const Backdrop &b)
{
	const QPointF center(b.area.center().x(), b.area.bottom());
	const double radius = b.unit * (b.Vertical() ? 190 : 150);

	b.painter.save();
	b.painter.translate(center);
	b.SetPen(2);
	for (int i = 0; i < 4; i++) {
		const double r = radius - i * 16 * b.unit;
		b.painter.drawEllipse(QPointF(0, 0), r, r);
	}
	for (int i = 0; i <= 72; i++) {
		const double angle = 180 + i * 2.5;
		const bool large = i % 4 == 0;
		const bool medium = i % 2 == 0;
		b.SetPen(large ? 3 : 1.6, large ? 0.95 : 0.6);
		const double length = large ? 2.05 : medium ? 1.7 : 1.4;
		b.painter.drawLine(Polar(radius * 1.12, angle), Polar(radius * length, angle));
	}
	b.painter.restore();
}

void DrawLight(const Backdrop &b)
{
	const QPointF center(b.area.center().x(), b.area.top() - 60 * b.unit);
	const double reach = b.unit * (b.Vertical() ? 760 : 460);

	QRadialGradient fade(center, reach);
	fade.setColorAt(0.0, WithAlpha(b.ornament, 0.95));
	fade.setColorAt(0.45, WithAlpha(b.ornament, 0.6));
	fade.setColorAt(1.0, WithAlpha(b.ornament, 0.0));
	for (int i = -20; i <= 20; i++) {
		b.painter.setPen(QPen(QBrush(fade), (i % 4 == 0 ? 3.2 : 1.6) * b.unit));
		const double angle = 90 + i * 3.2;
		b.painter.drawLine(center + Polar(100 * b.unit, angle), center + Polar(reach, angle));
	}
}

double Hill(double x, double seed)
{
	return 0.5 * std::sin(x * 2.1 + seed) + 0.3 * std::sin(x * 4.7 + seed * 2.3) +
	       0.2 * std::sin(x * 9.1 + seed * 4.1);
}

void DrawCalvary(const Backdrop &b)
{
	const QRectF &area = b.area;
	const double u = b.unit * (b.Vertical() ? 1.25 : 1.0);
	const double x = area.center().x();
	const double top = area.bottom() - 130 * u;

	/* The dawn, behind the cross in the middle. */
	const QPointF dawn(x, top - 120 * u);
	QRadialGradient fade(dawn, 350 * u);
	fade.setColorAt(0.0, WithAlpha(b.ornament, 0.8));
	fade.setColorAt(1.0, WithAlpha(b.ornament, 0.0));
	for (int i = 0; i < 90; i++) {
		b.painter.setPen(QPen(QBrush(fade), (i % 3 == 0 ? 2.2 : 1.2) * b.unit));
		b.painter.drawLine(dawn + Polar(180 * u, i * 4), dawn + Polar((i % 3 == 0 ? 330 : 270) * u, i * 4));
	}

	QPainterPath hill(QPointF(area.left(), area.bottom()));
	hill.lineTo(area.left(), area.bottom() - 20 * u);
	hill.cubicTo(QPointF(x - 420 * u, area.bottom() - 40 * u), QPointF(x - 260 * u, top), QPointF(x, top));
	hill.cubicTo(QPointF(x + 260 * u, top), QPointF(x + 420 * u, area.bottom() - 40 * u),
		     QPointF(area.right(), area.bottom() - 20 * u));
	hill.lineTo(area.right(), area.bottom());
	hill.closeSubpath();
	b.painter.fillPath(hill, b.background);
	b.painter.save();
	b.painter.setClipPath(hill, Qt::IntersectClip);
	for (int i = 0; i < 8; i++) {
		b.SetPen(i == 0 ? 3 : 1.6, 1.0 - i * 0.1);
		b.painter.drawPath(hill.translated(0, i * (14 + i) * u));
	}
	b.painter.restore();

	auto cross = [&](double cx, double base, double height, double thickness) {
		const double arm = height * 0.29;
		b.painter.fillRect(QRectF(cx - thickness / 2, base - height, thickness, height), b.ornament);
		b.painter.fillRect(QRectF(cx - arm, base - height * 0.74, arm * 2, thickness), b.ornament);
	};
	cross(x, top + 4 * u, 230 * u, 13 * u);
	cross(x - 190 * u, top + 26 * u, 150 * u, 9 * u);
	cross(x + 190 * u, top + 26 * u, 150 * u, 9 * u);
}

/** A rose seen from the front, made of open petals. */
void DrawRose(QPainter &painter, double radius)
{
	for (int ring = 0; ring < 4; ring++) {
		const double r = radius * (1.0 - ring * 0.24);
		const int petals = 6 - ring;
		for (int i = 0; i < petals; i++) {
			painter.save();
			painter.rotate(i * 360.0 / petals + ring * 31);
			QPainterPath petal(QPointF(r * 0.42, -r * 0.52));
			petal.cubicTo(QPointF(r * 0.95, -r * 0.62), QPointF(r * 1.15, r * 0.42),
				      QPointF(r * 0.5, r * 0.6));
			petal.cubicTo(QPointF(r * 0.72, r * 0.2), QPointF(r * 0.68, -r * 0.2),
				      QPointF(r * 0.42, -r * 0.52));
			painter.drawPath(petal);
			painter.restore();
		}
	}
	painter.drawEllipse(QPointF(0, 0), radius * 0.09, radius * 0.09);
}

void DrawFlowers(const Backdrop &b)
{
	const double u = b.unit * (b.Vertical() ? 1.05 : 1.0);
	/* In the two corners without the logo. */
	using Place = ReadyScene::LogoPlace;
	const bool mirror = b.logoPlace == Place::TopLeft || b.logoPlace == Place::BottomRight;
	for (bool start : {true, false}) {
		const bool left = start != mirror;
		b.painter.save();
		b.painter.translate(left ? b.area.left() : b.area.right(), start ? b.area.top() : b.area.bottom());
		b.painter.scale(left ? u : -u, start ? u : -u);

		const struct {
			QPointF control;
			QPointF end;
			int pairs;
		} branches[] = {
			{{260, 40}, {470, 70}, 7},
			{{40, 240}, {70, 440}, 7},
			{{190, 100}, {330, 190}, 5},
			{{100, 190}, {180, 330}, 5},
		};
		for (const auto &branch : branches) {
			QPainterPath curve(QPointF(60, 60));
			curve.quadTo(branch.control, branch.end);
			b.painter.setPen(QPen(b.ornament, 2));
			DrawBranch(b.painter, curve, branch.pairs, 54, 13, 40);
		}
		const struct {
			QPointF place;
			double radius;
		} roses[] = {{{215, 85}, 52}, {{85, 215}, 48}, {{105, 105}, 80}};
		for (const auto &rose : roses) {
			b.painter.save();
			b.painter.translate(rose.place);
			b.painter.setPen(Qt::NoPen);
			b.painter.setBrush(b.background);
			b.painter.drawEllipse(QPointF(0, 0), rose.radius, rose.radius);
			b.painter.setBrush(b.background);
			b.painter.setPen(QPen(b.ornament, 2.4, Qt::SolidLine, Qt::RoundCap));
			DrawRose(b.painter, rose.radius);
			b.painter.restore();
		}
		b.painter.restore();
	}
}

void DrawMountains(const Backdrop &b)
{
	const QRectF &area = b.area;
	const double u = b.unit;
	const double scale = b.Vertical() ? 1.35 : 1.0;

	const struct {
		double base;
		double height;
		double seed;
		double alpha;
	} ridges[] = {{330, 130, 0.4, 0.45}, {225, 110, 2.6, 0.7}, {110, 70, 4.4, 1.0}};

	for (const auto &ridge : ridges) {
		std::vector<QPointF> points;
		for (double x = area.left(); x <= area.right() + 1; x += 4 * u) {
			const double wave = Hill((x - area.left()) / (520 * u), ridge.seed);
			/* The teeth make it a mountain and not a wave. */
			const double tooth = 0.34 * (1.0 - std::abs(std::sin(x / (83 * u) + ridge.seed))) +
					     0.12 * (1.0 - std::abs(std::sin(x / (29 * u))));
			points.emplace_back(x,
					    area.bottom() - (ridge.base + (wave + tooth) * ridge.height) * scale * u);
		}

		QPainterPath line(points.front());
		for (const QPointF &point : points) {
			line.lineTo(point);
		}
		QPainterPath shape = line;
		shape.lineTo(area.bottomRight());
		shape.lineTo(area.bottomLeft());
		shape.closeSubpath();
		b.painter.fillPath(shape, b.background);

		b.painter.save();
		b.painter.setClipPath(shape, Qt::IntersectClip);
		for (size_t i = 0; i < points.size(); i += 3) {
			const double length = (60 + 50 * std::abs(std::sin(i * 0.23))) * scale * u;
			QLinearGradient fade(points[i], points[i] + QPointF(0, length));
			fade.setColorAt(0, WithAlpha(b.ornament, ridge.alpha * 0.75));
			fade.setColorAt(1, WithAlpha(b.ornament, 0));
			b.painter.setPen(QPen(QBrush(fade), 1.6 * u));
			b.painter.drawLine(points[i], points[i] + QPointF(-length * 0.35, length));
		}
		b.painter.restore();
		b.SetPen(2.6, ridge.alpha);
		b.painter.drawPath(line);
	}
}

void DrawBunting(const Backdrop &b)
{
	const QRectF &area = b.area;
	const int count = b.Vertical() ? 2 : 4;
	const double width = area.width() / count;
	const double u = b.unit;
	const double drop = b.Vertical() ? 250 * u : 190 * u;

	for (int i = 0; i < count; i++) {
		const double left = area.left() + i * width;
		for (int fold = 0; fold < 11; fold++) {
			const double depth = drop * (0.18 + 0.082 * fold);
			const double inset = width * 0.012 * (10 - fold);
			QPainterPath curve(QPointF(left + inset, area.top()));
			curve.cubicTo(QPointF(left + width * 0.2, area.top() + depth * 1.3),
				      QPointF(left + width * 0.8, area.top() + depth * 1.3),
				      QPointF(left + width - inset, area.top()));
			b.SetPen(fold == 10 ? 4 : fold % 3 == 0 ? 2.6 : 1.5, fold == 10 ? 1.0 : 0.75);
			b.painter.drawPath(curve);
		}
	}
	/* The ends of the cloth hang between the folds. */
	for (int i = 0; i <= count; i++) {
		const double x = area.left() + i * width;
		const double half = 34 * u;
		QPainterPath tail(QPointF(x - half * 0.5, area.top()));
		tail.lineTo(x - half, area.top() + drop * 1.12);
		tail.lineTo(x, area.top() + drop * 1.28);
		tail.lineTo(x + half, area.top() + drop * 1.12);
		tail.lineTo(x + half * 0.5, area.top());
		tail.closeSubpath();
		b.painter.fillPath(tail, b.background);
		b.SetPen(2.6);
		b.painter.drawPath(tail);
		b.SetPen(1.5, 0.75);
		for (double fold : {-0.5, 0.0, 0.5}) {
			b.painter.drawLine(QPointF(x + fold * half * 0.5, area.top()),
					   QPointF(x + fold * half, area.top() + drop * (1.2 - 0.16 * std::abs(fold))));
		}
	}
}

void DrawBethlehem(const Backdrop &b)
{
	const QRectF &area = b.area;
	const double u = b.unit * (b.Vertical() ? 1.25 : 1.0);
	const QPointF star(area.center().x(), area.top() + (b.Vertical() ? 330 : 150) * b.unit);

	b.painter.save();
	b.painter.translate(star);
	auto ray = [&](double angle, double length, double width) {
		b.painter.save();
		b.painter.rotate(angle);
		QPainterPath path(QPointF(0, -width));
		path.lineTo(length, 0);
		path.lineTo(0, width);
		path.closeSubpath();
		b.painter.fillPath(path, b.ornament);
		b.painter.restore();
	};
	for (int i = 0; i < 4; i++) {
		ray(45 + i * 90, 46 * u, 7 * u);
	}
	ray(-90, 100 * u, 8 * u);
	ray(0, 88 * u, 8 * u);
	ray(180, 88 * u, 8 * u);
	ray(90, 130 * u, 8 * u);
	for (int i = 0; i < 48; i++) {
		b.SetPen(1.5, 0.55);
		b.painter.drawLine(Polar(62 * u, i * 7.5 + 3.75), Polar((i % 2 ? 92 : 78) * u, i * 7.5 + 3.75));
	}
	b.painter.restore();

	/* The town, on the hills. */
	auto ground = [&](double x, double seed) {
		return area.bottom() - (70 + 26 * Hill((x - area.left()) / (600 * u), seed)) * u;
	};
	auto hill = [&](double seed, double raise, double alpha) {
		QPainterPath path(QPointF(area.left(), area.bottom()));
		for (double x = area.left(); x <= area.right() + 1; x += 6 * u) {
			path.lineTo(x, ground(x, seed) - raise * u);
		}
		path.lineTo(area.bottomRight());
		path.closeSubpath();
		b.painter.fillPath(path, b.background);
		b.SetPen(2.4, alpha);
		b.painter.drawPath(path);
	};
	hill(1.2, 62, 0.45);

	const struct {
		double x;
		double width;
		double height;
		bool dome;
	} houses[] = {{-330, 74, 46, false}, {-262, 58, 66, true}, {-208, 84, 54, false},
		      {-120, 64, 84, false}, {-62, 92, 58, true},  {30, 70, 92, false},
		      {96, 96, 56, false},   {186, 62, 72, true},  {244, 90, 44, false}};
	for (const auto &house : houses) {
		const double x = area.center().x() + house.x * u;
		const double base = ground(x, 3.3) + 12 * u;
		const QRectF wall(x, base - house.height * u, house.width * u, house.height * u + 30 * u);
		b.SetPen(2.2);
		b.painter.setBrush(b.background);
		if (house.dome) {
			const double r = house.width * u * 0.36;
			b.painter.drawPie(QRectF(wall.center().x() - r, wall.top() - r, 2 * r, 2 * r), 0, 180 * 16);
		}
		b.painter.drawRect(wall);
		const double door = 9 * u;
		QPainterPath window;
		window.moveTo(wall.center().x() - door, wall.top() + 34 * u);
		window.lineTo(wall.center().x() - door, wall.top() + 20 * u);
		window.arcTo(QRectF(wall.center().x() - door, wall.top() + 11 * u, 2 * door, 2 * door), 180, -180);
		window.lineTo(wall.center().x() + door, wall.top() + 34 * u);
		window.closeSubpath();
		b.painter.fillPath(window, b.ornament);
	}
	hill(3.3, 0, 1.0);
}

struct Art {
	/** One of the two. */
	void (*emblem)(QPainter &) = nullptr;
	void (*backdrop)(const Backdrop &) = nullptr;
	/** Where the text goes, as a part of the height: from and to. */
	double top = 0.13;
	double bottom = 0.87;
	double verticalTop = 0.16;
	double verticalBottom = 0.76;
	/** Height of the emblem, compared with the usual one. */
	double emblemSize = 1.0;
	/** Pixels at the top that the logo of a corner has to avoid. */
	double occupiedTop = 0;
};

Art FindArt(const QString &id)
{
	if (id == "start") {
		return {nullptr, DrawSunrise, 0.12, 0.65, 0.16, 0.72};
	} else if (id == "prayer") {
		return {nullptr, DrawLight, 0.32, 0.86, 0.3, 0.76};
	} else if (id == "offering") {
		return {DrawWheat, nullptr};
	} else if (id == "supper") {
		return {DrawSupper, nullptr};
	} else if (id == "notice") {
		return {DrawDivider, nullptr, 0.13, 0.87, 0.16, 0.76, 0.2};
	} else if (id == "farewell") {
		return {DrawBible, nullptr};
	} else if (id == "new-year") {
		return {DrawClock, nullptr};
	} else if (id == "easter") {
		return {nullptr, DrawCalvary, 0.09, 0.5, 0.16, 0.66};
	} else if (id == "marriage") {
		return {DrawRings, nullptr};
	} else if (id == "mother") {
		return {nullptr, DrawFlowers, 0.18, 0.82, 0.26, 0.72};
	} else if (id == "father") {
		return {nullptr, DrawMountains, 0.1, 0.58, 0.16, 0.66};
	} else if (id == "independence") {
		return {nullptr, DrawBunting, 0.34, 0.88, 0.28, 0.76, 1.0, 390};
	} else if (id == "anniversary") {
		return {DrawWreath, nullptr};
	} else if (id == "christmas") {
		return {nullptr, DrawBethlehem, 0.36, 0.78, 0.36, 0.72};
	}
	return {};
}

void DrawFrame(QPainter &painter, const QRectF &size, const QColor &color, double unit)
{
	/* Two lines. The inner one turns at the corners, like the frame of a diploma. */
	painter.setBrush(Qt::NoBrush);
	painter.setPen(QPen(color, 4 * unit));
	const double outer = 30 * unit;
	painter.drawRect(size.adjusted(outer, outer, -outer, -outer));

	const double inner = 44 * unit;
	const double notch = 30 * unit;
	const QRectF r = size.adjusted(inner, inner, -inner, -inner);
	QPainterPath path(QPointF(r.left() + notch, r.top()));
	path.lineTo(r.right() - notch, r.top());
	path.arcTo(QRectF(r.right() - notch, r.top() - notch, 2 * notch, 2 * notch), 180, 90);
	path.lineTo(r.right(), r.bottom() - notch);
	path.arcTo(QRectF(r.right() - notch, r.bottom() - notch, 2 * notch, 2 * notch), 90, 90);
	path.lineTo(r.left() + notch, r.bottom());
	path.arcTo(QRectF(r.left() - notch, r.bottom() - notch, 2 * notch, 2 * notch), 0, 90);
	path.lineTo(r.left(), r.top() + notch);
	path.arcTo(QRectF(r.left() - notch, r.top() - notch, 2 * notch, 2 * notch), 270, 90);
	painter.setPen(QPen(color, 1.8 * unit));
	painter.drawPath(path);
}

QFont LoadFont(const char *resource, const char *fallback)
{
	const int id = QFontDatabase::addApplicationFont(resource);
	const QStringList families = QFontDatabase::applicationFontFamilies(id);
	return QFont(families.isEmpty() ? QString(fallback) : families.first());
}

/** A white logo cannot be seen on a light card, nor a black one on a dark card. Those take the color of the text. */
QImage WithContrast(const QImage &logo, bool lightBackground, const QColor &ink)
{
	if (logo.isNull() || !logo.hasAlphaChannel()) {
		return logo;
	}

	const QImage sample = logo.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation)
				      .convertToFormat(QImage::Format_ARGB32);
	int hidden = 0;
	int visible = 0;
	int transparent = 0;
	for (int y = 0; y < sample.height(); y++) {
		for (int x = 0; x < sample.width(); x++) {
			const QColor color = sample.pixelColor(x, y);
			if (color.alpha() < 128) {
				transparent++;
				continue;
			}
			const int light = color.lightness();
			const bool gray = std::max({color.red(), color.green(), color.blue()}) -
						  std::min({color.red(), color.green(), color.blue()}) <
					  24;
			(gray && (lightBackground ? light > 200 : light < 55) ? hidden : visible)++;
		}
	}
	/* Only the logos of a single color. A solid rectangle would hide its own text. */
	if (!hidden || !transparent || visible * 50 > hidden) {
		return logo;
	}

	QImage result = logo.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	QPainter painter(&result);
	painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
	painter.fillRect(result.rect(), ink);
	return result;
}

struct TextBlock {
	QString text;
	QFont font;
	/** The width that leaves the lines with a similar length. */
	double width = 0;
	double height = 0;
};

constexpr int textFlags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;

TextBlock Measure(const QString &text, QFont font, double pixels, double maxWidth, bool &fits)
{
	TextBlock block{text, font};
	if (text.isEmpty()) {
		return block;
	}
	block.font.setPixelSize(std::max(1, (int)std::lround(pixels)));
	const QFontMetricsF metrics(block.font);
	auto measure = [&](double width) {
		return metrics.boundingRect(QRectF(0, 0, width, 100000), textFlags, text);
	};
	const QRectF full = measure(maxWidth);
	/* A long word does not wrap. */
	fits = fits && full.width() <= maxWidth + 1;

	double low = maxWidth * 0.3;
	double high = maxWidth;
	for (int i = 0; i < 9; i++) {
		const double middle = (low + high) / 2;
		const QRectF rect = measure(middle);
		if (rect.height() > full.height() + 0.5 || rect.width() > middle + 0.5) {
			low = middle;
		} else {
			high = middle;
		}
	}
	block.width = std::ceil(high) + 1;
	block.height = full.height();
	return block;
}

QImage DrawEmblem(void (*emblem)(QPainter &), double height, const QColor &color)
{
	/* With its own transparency, because some erase a part. */
	QImage image(QSize((int)std::ceil(height * 1.8), (int)std::ceil(height * 1.05)),
		     QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	QPainter painter(&image);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.translate(image.width() / 2.0, image.height() / 2.0);
	painter.scale(height / 2, height / 2);
	QPen pen(color, 0.026);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	painter.setPen(pen);
	emblem(painter);
	return image;
}

} // namespace

const std::vector<ReadySceneDesign> &ReadySceneDesigns()
{
#define DESIGN(id, key, background, ornament, seasonal)                                                              \
	{id,                                                                                                         \
	 "JCStream.Ready." key,                                                                                      \
	 "JCStream.Ready." key ".Title",                                                                             \
	 "JCStream.Ready." key ".Detail",                                                                            \
	 background,                                                                                                 \
	 ornament,                                                                                                   \
	 seasonal}
	static const std::vector<ReadySceneDesign> designs = {
		DESIGN("start", "Start", "#14233c", "#cfae6d", false),
		DESIGN("prayer", "Prayer", "#1a3338", "#d8c48f", false),
		DESIGN("offering", "Offering", "#352a1c", "#d3a95c", false),
		DESIGN("supper", "Supper", "#451420", "#d9b679", false),
		DESIGN("notice", "Notice", "#262c35", "#c5b48c", false),
		DESIGN("farewell", "Farewell", "#1d2b4a", "#d4bd8a", false),
		DESIGN("new-year", "NewYear", "#101623", "#d6b56c", true),
		DESIGN("easter", "Easter", "#2d1d3d", "#dcbf85", true),
		DESIGN("marriage", "Marriage", "#f3ecdf", "#94703a", true),
		DESIGN("mother", "Mother", "#55202f", "#e4bfa9", true),
		DESIGN("father", "Father", "#1f3029", "#c9b27c", true),
		DESIGN("independence", "Independence", "#1c4675", "#eef2f6", true),
		DESIGN("anniversary", "Anniversary", "#1d1b1a", "#d2ae62", true),
		DESIGN("christmas", "Christmas", "#12322a", "#dfc07c", true),
	};
#undef DESIGN
	return designs;
}

const ReadySceneDesign *FindReadySceneDesign(const QString &id)
{
	for (const ReadySceneDesign &design : ReadySceneDesigns()) {
		if (id == design.id) {
			return &design;
		}
	}
	return nullptr;
}

QImage ReadPicture(const QString &path, const QSize &maxSize)
{
	if (path.isEmpty()) {
		return QImage();
	}
	QImageReader reader(path);
	reader.setAutoTransform(true);
	const QSize size = reader.size();
	const bool vector = reader.format() == "svg" || reader.format() == "svgz";
	if (size.isValid() && (vector || size.width() > maxSize.width() || size.height() > maxSize.height())) {
		reader.setScaledSize(size.scaled(maxSize, Qt::KeepAspectRatio));
	}
	return reader.read();
}

QImage DrawReadyScene(const ReadyScene &scene, const QSize &size)
{
	const QRectF whole(QPointF(0, 0), QSizeF(size));
	const double unit = std::min(size.width(), size.height()) / 1080.0;
	const bool vertical = size.height() > size.width();
	const Art art = FindArt(scene.design);
	const QColor ink = IsLight(scene.background) ? QColor("#2a2320") : QColor("#f8f3e7");

	QImage image(size, QImage::Format_RGB32);
	image.fill(scene.background);
	QPainter painter(&image);
	painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);

	/* Twice the size, because a wide picture is cropped a lot in the vertical version. */
	const int longest = 2 * std::max(size.width(), size.height());
	const QImage picture = ReadPicture(scene.picture, QSize(longest, longest));
	if (!picture.isNull()) {
		const QSizeF covered = QSizeF(picture.size()).scaled(whole.size(), Qt::KeepAspectRatioByExpanding);
		painter.drawImage(
			QRectF(QPointF((whole.width() - covered.width()) / 2, (whole.height() - covered.height()) / 2),
			       covered),
			picture);
		/* The color goes over the picture, so the text can be read on any of them. */
		painter.fillRect(whole, WithAlpha(scene.background, 0.62));
	} else {
		QRadialGradient light(whole.center(), std::hypot(whole.width(), whole.height()) / 2);
		light.setColorAt(0, Mix(scene.background, Qt::white, IsLight(scene.background) ? 0.35 : 0.06));
		light.setColorAt(1, Mix(scene.background, Qt::black, IsLight(scene.background) ? 0.04 : 0.22));
		painter.fillRect(whole, light);

		if (art.backdrop) {
			const double inset = 44 * unit;
			const QRectF area = whole.adjusted(inset, inset, -inset, -inset);
			painter.save();
			painter.setClipRect(area);
			art.backdrop({painter, area, unit, scene.background, scene.ornament,
				      scene.logo.isEmpty() ? ReadyScene::LogoPlace::Center : scene.logoPlace});
			painter.restore();
		}
	}
	DrawFrame(painter, whole, scene.ornament, unit);

	/* Logo in a corner. In vertical, away from the buttons of Instagram and TikTok. */
	const double logoHeight = 170 * unit * scene.logoSize / 100.0;
	const QImage logo = WithContrast(ReadPicture(scene.logo, QSize(1600, 1600)), IsLight(scene.background), ink);
	const QSizeF logoSize = logo.isNull()
					? QSizeF()
					: QSizeF(logo.size()).scaled(logoHeight * 2.6, logoHeight, Qt::KeepAspectRatio);
	const bool logoInCenter = !logo.isNull() && scene.logoPlace == ReadyScene::LogoPlace::Center;
	double top = whole.height() * (vertical ? art.verticalTop : art.top);
	double bottom = whole.height() * (vertical ? art.verticalBottom : art.bottom);
	if (!picture.isNull()) {
		/* There is no drawing to avoid. */
		top = whole.height() * (vertical ? 0.16 : 0.13);
		bottom = whole.height() * (vertical ? 0.76 : 0.87);
	}
	if (!logo.isNull() && !logoInCenter) {
		using Place = ReadyScene::LogoPlace;
		const bool left = scene.logoPlace == Place::TopLeft || scene.logoPlace == Place::BottomLeft;
		const bool above = scene.logoPlace == Place::TopLeft || scene.logoPlace == Place::TopRight;
		const double side = 84 * unit;
		const double occupied = picture.isNull() ? art.occupiedTop * unit * (vertical ? 1.0 : 0.76) : 0;
		const double marginTop = std::max(vertical ? 200 * unit : side, occupied);
		const double marginBottom = vertical ? 400 * unit : side;
		const QPointF corner(left ? side : whole.width() - side - logoSize.width(),
				     above ? marginTop : whole.height() - marginBottom - logoSize.height());
		painter.drawImage(QRectF(corner, logoSize), logo);
		if (vertical) {
			/* There is no room beside the text. */
			if (above) {
				top = std::max(top, corner.y() + logoSize.height() + 30 * unit);
			} else {
				bottom = std::min(bottom, corner.y() - 30 * unit);
			}
		}
	}

	/* From top to bottom: logo or emblem, title, line and detail. */
	static const QFont titleFont = LoadFont(":/worship/Marcellus-Regular.ttf", "Georgia");
	static const QFont detailFont = LoadFont(":/worship/CrimsonText-SemiBold.ttf", "Georgia");
	const double textWidth = whole.width() - 2 * (vertical ? 100 : 250) * unit;
	const double available = bottom - top;

	double scale = 1.0;
	double headHeight = 0;
	double headGap = 0;
	double middleGap = 0;
	double total = 0;
	TextBlock title;
	TextBlock detail;
	const QString titleText = scene.title.trimmed();
	const QString detailText = scene.detail.trimmed();
	for (;; scale *= 0.94) {
		bool fits = true;
		title = Measure(titleText, titleFont, 128 * unit * scale, textWidth, fits);
		detail = Measure(detailText, detailFont, 64 * unit * scale, textWidth, fits);
		headHeight = logoInCenter ? logoSize.height()
			     : art.emblem ? 250 * unit * art.emblemSize * std::max(scale, 0.7)
					  : 0;
		headGap = headHeight > 0 ? 44 * unit * scale : 0;
		middleGap = titleText.isEmpty() || detailText.isEmpty() ? 0 : 66 * unit * scale;
		total = headHeight + headGap + title.height + middleGap + detail.height;
		if ((fits && total <= available) || scale < 0.25) {
			break;
		}
	}

	const double x = whole.center().x();
	double y = top + (available - total) / 2;
	if (logoInCenter) {
		painter.drawImage(QRectF(QPointF(x - logoSize.width() / 2, y), logoSize), logo);
	} else if (art.emblem) {
		const QImage emblem = DrawEmblem(
			art.emblem, 250 * unit * (art.emblemSize < 1 ? 0.6 : std::max(scale, 0.7)), scene.ornament);
		painter.drawImage(QPointF(x - emblem.width() / 2.0, y + (headHeight - emblem.height()) / 2), emblem);
	}
	y += headHeight + headGap;

	auto drawText = [&](const TextBlock &block, const QColor &color) {
		painter.setFont(block.font);
		painter.setPen(color);
		painter.drawText(QRectF(x - block.width / 2, y, block.width, block.height + 4),
				 textFlags | Qt::TextDontClip, block.text);
		y += block.height;
	};
	drawText(title, ink);
	if (middleGap > 0) {
		const double line = y + middleGap / 2;
		painter.setPen(QPen(scene.ornament, 2.4 * unit));
		painter.drawLine(QPointF(x - 90 * unit, line), QPointF(x + 90 * unit, line));
	}
	y += middleGap;
	drawText(detail, WithAlpha(ink, 0.92));
	return image;
}

} // namespace JCStream
