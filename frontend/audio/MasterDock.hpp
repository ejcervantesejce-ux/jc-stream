#pragma once

#include "MasterAudio.hpp"

#include <QTimer>
#include <QWidget>

class QLabel;

namespace JCStream {

/** A horizontal scale with the zone where the loudness should be. */
class LoudnessBar : public QWidget {
	Q_OBJECT

	double lufs = JC_SILENCE;

protected:
	void paintEvent(QPaintEvent *event) override;

public:
	/** The platforms do not publish a number, and they are around -14. */
	static constexpr double low = -18.0;
	static constexpr double high = -12.0;

	explicit LoudnessBar(QWidget *parent);

	void SetLoudness(double lufs);
	static QColor ColorOf(double lufs);
};

/** Shows how loud the stream is, and turns the protection against clipping on and off. */
class MasterDock : public QWidget {
	Q_OBJECT

	MasterAudio *master;
	QTimer timer;
	QLabel *state;
	QLabel *value;
	LoudnessBar *bar;
	QLabel *average;
	QLabel *limiter;
	/** Lowest gain of the last moments, so that it can be read. */
	double shownGain = 0.0;

	void Read();

public:
	MasterDock(QWidget *parent, MasterAudio *master);
};

} // namespace JCStream
