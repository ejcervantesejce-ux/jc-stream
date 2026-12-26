#pragma once

#include <jc-audio-dsp.h>

#include <QWidget>

namespace JCStream {

/** Draws the curve of the equalizer. The bands are moved with the mouse. */
class EqualizerGraph : public QWidget {
	Q_OBJECT

	jc_strip_settings settings = {};
	double sampleRate = 48000.0;
	int selected = 1;
	bool dragging = false;

	double XOf(double freq) const;
	double YOf(double gain) const;
	double FreqAt(double x) const;
	double GainAt(double y) const;
	QPointF PointOf(int band) const;
	int BandAt(const QPointF &position) const;

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	void wheelEvent(QWheelEvent *event) override;

public:
	static constexpr double minFreq = 20.0;
	static constexpr double maxFreq = 20000.0;
	static constexpr double maxGain = 18.0;
	static constexpr double minQ = 0.3;
	static constexpr double maxQ = 8.0;

	explicit EqualizerGraph(QWidget *parent);

	void SetSettings(const jc_strip_settings &settings);
	int Selected() const { return selected; }
	void Select(int band);

	static QColor ColorOf(int band);

signals:
	void BandSelected(int band);
	/** While the mouse moves. */
	void BandChanged(int band, jc_band value);
	/** When the change is finished. */
	void BandCommitted();
};

} // namespace JCStream
