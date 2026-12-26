#include "EqualizerGraph.hpp"

#include <OBSApp.hpp>

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>

#include "moc_EqualizerGraph.cpp"

namespace JCStream {

namespace {

constexpr double margin = 6.0;
constexpr double labelHeight = 16.0;
constexpr double pointRadius = 9.0;
/** The part of the graph above and below the highest gain. */
constexpr double visibleGain = EqualizerGraph::maxGain + 3.0;

const QColor background(18, 21, 28);
const QColor gridColor(255, 255, 255, 22);
const QColor zeroColor(255, 255, 255, 70);
const QColor textColor(255, 255, 255, 130);
const QColor curveColor(94, 200, 255);

} // namespace

EqualizerGraph::EqualizerGraph(QWidget *parent) : QWidget(parent)
{
	setMinimumSize(320, 210);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	setToolTip(QTStr("JCStream.Audio.Graph.Help"));
	setAccessibleName(QTStr("JCStream.Audio.Equalizer"));

	obs_audio_info info = {};
	if (obs_get_audio_info(&info)) {
		sampleRate = info.samples_per_sec;
	}
}

QColor EqualizerGraph::ColorOf(int band)
{
	static const std::array<QColor, JC_EQ_BANDS> colors = {QColor(255, 107, 107), QColor(255, 169, 77),
							       QColor(255, 224, 102), QColor(105, 219, 124),
							       QColor(116, 192, 252), QColor(204, 153, 255)};
	return colors[band];
}

double EqualizerGraph::XOf(double freq) const
{
	const double position = std::log(freq / minFreq) / std::log(maxFreq / minFreq);
	return margin + position * (width() - 2.0 * margin);
}

double EqualizerGraph::FreqAt(double x) const
{
	const double position = std::clamp((x - margin) / (width() - 2.0 * margin), 0.0, 1.0);
	return minFreq * std::pow(maxFreq / minFreq, position);
}

double EqualizerGraph::YOf(double gain) const
{
	const double area = height() - 2.0 * margin - labelHeight;
	return margin + (visibleGain - gain) / (2.0 * visibleGain) * area;
}

double EqualizerGraph::GainAt(double y) const
{
	const double area = height() - 2.0 * margin - labelHeight;
	return std::clamp(visibleGain - (y - margin) / area * 2.0 * visibleGain, -maxGain, maxGain);
}

QPointF EqualizerGraph::PointOf(int band) const
{
	return {XOf(settings.bands[band].freq), YOf(settings.bands[band].gain)};
}

int EqualizerGraph::BandAt(const QPointF &position) const
{
	int closest = -1;
	double closestDistance = pointRadius * 2.0;
	for (int band = 0; band < JC_EQ_BANDS; band++) {
		const QPointF difference = PointOf(band) - position;
		const double distance = std::hypot(difference.x(), difference.y());
		if (distance < closestDistance) {
			closest = band;
			closestDistance = distance;
		}
	}
	return closest;
}

void EqualizerGraph::SetSettings(const jc_strip_settings &newSettings)
{
	settings = newSettings;
	update();
}

void EqualizerGraph::Select(int band)
{
	if (selected != band) {
		selected = band;
		update();
		emit BandSelected(band);
	}
}

void EqualizerGraph::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(background);
	painter.drawRoundedRect(rect(), 6, 6);

	QFont small = font();
	small.setPointSizeF(std::max(7.0, small.pointSizeF() * 0.8));
	painter.setFont(small);

	const double bottom = height() - margin - labelHeight;
	for (double freq : {20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0}) {
		const double x = XOf(freq);
		painter.setPen(gridColor);
		painter.drawLine(QPointF(x, margin), QPointF(x, bottom));
		painter.setPen(textColor);
		const QString text = freq >= 1000.0 ? QStringLiteral("%1k").arg(freq / 1000.0) : QString::number(freq);
		QRectF box(x - 20.0, bottom, 40.0, labelHeight);
		box.moveLeft(std::clamp(box.left(), 0.0, width() - box.width()));
		const auto align = freq == minFreq ? Qt::AlignLeft
						   : (freq == maxFreq ? Qt::AlignRight : Qt::AlignHCenter);
		painter.drawText(box.adjusted(4, 0, -4, 0), align | Qt::AlignVCenter, text);
	}
	for (double gain : {-18.0, -12.0, -6.0, 0.0, 6.0, 12.0, 18.0}) {
		const double y = YOf(gain);
		painter.setPen(gain == 0.0 ? zeroColor : gridColor);
		painter.drawLine(QPointF(margin, y), QPointF(width() - margin, y));
		painter.setPen(textColor);
		painter.drawText(QPointF(margin + 2.0, y - 2.0),
				 gain > 0.0 ? QStringLiteral("+%1").arg(gain) : QString::number(gain));
	}

	/* The same filters that process the sound. */
	std::array<jc_coefs, JC_EQ_BANDS> filters;
	for (int band = 0; band < JC_EQ_BANDS; band++) {
		const jc_band &value = settings.bands[band];
		filters[band] = jc_design(jc_band_shape(band), sampleRate, value.freq, value.gain, value.q);
	}
	const std::array<jc_coefs, 2> lowCut = {
		jc_design(JC_HIGH_PASS, sampleRate, settings.low_cut_freq, 0.0, 0.54119610),
		jc_design(JC_HIGH_PASS, sampleRate, settings.low_cut_freq, 0.0, 1.30656296)};

	const auto respond = [this](const jc_coefs &filter, double freq) {
		return jc_response_db(&filter, sampleRate, std::min(freq, sampleRate * 0.49));
	};
	QPainterPath curve, own;
	for (double x = margin; x <= width() - margin; x += 1.0) {
		const double freq = FreqAt(x);
		double gain = 0.0;
		if (settings.eq) {
			for (const jc_coefs &filter : filters) {
				gain += respond(filter, freq);
			}
		}
		if (settings.low_cut) {
			gain += respond(lowCut[0], freq) + respond(lowCut[1], freq);
		}
		const QPointF point(x, YOf(gain));
		const QPointF ownPoint(x, YOf(respond(filters[selected], freq)));
		if (x == margin) {
			curve.moveTo(point);
			own.moveTo(ownPoint);
		} else {
			curve.lineTo(point);
			own.lineTo(ownPoint);
		}
	}

	painter.setClipRect(QRectF(margin, margin, width() - 2.0 * margin, bottom - margin));
	if (settings.eq) {
		own.lineTo(width() - margin, YOf(0.0));
		own.lineTo(margin, YOf(0.0));
		own.closeSubpath();
		QColor fill = ColorOf(selected);
		fill.setAlpha(50);
		painter.fillPath(own, fill);
	}
	painter.setBrush(Qt::NoBrush);
	painter.setPen(QPen(curveColor, 2.5));
	painter.drawPath(curve);

	painter.setClipping(false);

	painter.setOpacity(settings.eq ? 1.0 : 0.35);
	QFont bold = font();
	bold.setBold(true);
	bold.setPointSizeF(small.pointSizeF());
	painter.setFont(bold);
	for (int band = 0; band < JC_EQ_BANDS; band++) {
		const QPointF point = PointOf(band);
		painter.setBrush(ColorOf(band));
		painter.setPen(band == selected ? QPen(Qt::white, 2.5) : QPen(background, 1.5));
		painter.drawEllipse(point, pointRadius, pointRadius);
		painter.setPen(background);
		painter.drawText(QRectF(point.x() - pointRadius, point.y() - pointRadius, 2 * pointRadius,
					2 * pointRadius),
				 Qt::AlignCenter, QString::number(band + 1));
	}
}

void EqualizerGraph::mousePressEvent(QMouseEvent *event)
{
	const int band = event->button() == Qt::LeftButton ? BandAt(event->position()) : -1;
	if (band >= 0) {
		Select(band);
		dragging = settings.eq;
	}
}

void EqualizerGraph::mouseMoveEvent(QMouseEvent *event)
{
	if (!dragging) {
		setCursor(settings.eq && BandAt(event->position()) >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
		return;
	}
	jc_band value = settings.bands[selected];
	value.freq = std::round(FreqAt(event->position().x()));
	value.gain = std::round(GainAt(event->position().y()) * 10.0) / 10.0;
	emit BandChanged(selected, value);
}

void EqualizerGraph::mouseReleaseEvent(QMouseEvent *event)
{
	if (dragging && event->button() == Qt::LeftButton) {
		dragging = false;
		emit BandCommitted();
	}
}

void EqualizerGraph::mouseDoubleClickEvent(QMouseEvent *event)
{
	const int band = BandAt(event->position());
	if (band < 0 || !settings.eq) {
		return;
	}
	Select(band);
	jc_band value = settings.bands[band];
	value.gain = 0.0;
	emit BandChanged(band, value);
	emit BandCommitted();
}

void EqualizerGraph::wheelEvent(QWheelEvent *event)
{
	/* Only over a band, so that the window can still scroll. */
	const int band = BandAt(event->position());
	if (band < 0 || !settings.eq) {
		event->ignore();
		return;
	}
	Select(band);
	jc_band value = settings.bands[band];
	value.q = std::clamp(value.q * std::pow(1.1, event->angleDelta().y() / 120.0), minQ, maxQ);
	value.q = std::round(value.q * 100.0) / 100.0;
	emit BandChanged(band, value);
	emit BandCommitted();
	event->accept();
}

} // namespace JCStream
