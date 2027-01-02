#pragma once

#include <obs.hpp>

#include <QTimer>
#include <QWidget>

class OBSQTDisplay;
class QComboBox;
class QLabel;
class QSlider;

namespace JCStream {

class MultistreamEngine;

/** Preview of the vertical canvas and how the program fits in it. */
class VerticalDock : public QWidget {
	Q_OBJECT

	MultistreamEngine *engine;
	OBSCanvas canvas;

	OBSQTDisplay *preview;
	QComboBox *framing;
	QSlider *position;
	QLabel *subject;
	QTimer subjectTimer;
	/** The controls, when they open apart from the preview. */
	QWidget *popup = nullptr;

	static void Draw(void *data, uint32_t cx, uint32_t cy);
	void ApplyFraming();
	void UpdateControls();
	void UpdateSubject();

public:
	/** @param compact only the preview, and the controls open with ShowControls. */
	VerticalDock(QWidget *parent, MultistreamEngine *engine, bool compact = false);
	~VerticalDock();

	void ShowControls(const QPoint &position);
};

} // namespace JCStream
