#include "Drawing.hpp"

#include <QFontDatabase>
#include <QImageReader>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace JCStream {

namespace {

QFont LoadFont(const char *resource, const char *fallback)
{
	const int id = QFontDatabase::addApplicationFont(resource);
	const QStringList families = QFontDatabase::applicationFontFamilies(id);
	return QFont(families.isEmpty() ? QString(fallback) : families.first());
}

} // namespace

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

QColor InkOn(const QColor &background)
{
	return IsLight(background) ? QColor("#2a2320") : QColor("#f8f3e7");
}

QFont TitleFont()
{
	static const QFont font = LoadFont(":/worship/Marcellus-Regular.ttf", "Georgia");
	return font;
}

QFont DetailFont()
{
	static const QFont font = LoadFont(":/worship/CrimsonText-SemiBold.ttf", "Georgia");
	return font;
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

} // namespace JCStream
