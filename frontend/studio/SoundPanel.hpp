#pragma once

#include <obs.hpp>

#include <QTimer>
#include <QWidget>

#include <atomic>
#include <memory>
#include <vector>

class QLabel;
class QPushButton;
class QSlider;
class QVBoxLayout;

namespace JCStream {

class MasterAudio;

/** A level from -60 dB to 0. */
class SoundMeter : public QWidget {
	float level = -100.0f;

protected:
	void paintEvent(QPaintEvent *event) override;

public:
	explicit SoundMeter(QWidget *parent);
	/** In dB. It goes up at once and comes down little by little. */
	void SetLevel(float decibels);
};

/** What is heard on air and a fader for each source of sound. */
class SoundPanel : public QWidget {
	Q_OBJECT

	struct Strip {
		OBSWeakSource source;
		QString uuid;
		QWidget *widget;
		QLabel *name;
		QPushButton *listen;
		QPushButton *mute;
		SoundMeter *meter;
		QSlider *slider;
		obs_fader_t *fader;
		obs_volmeter_t *volmeter;
		/** Written by the audio thread. */
		std::atomic<float> peak = -100.0f;

		~Strip();
	};

	MasterAudio *master;
	QLabel *state;
	SoundMeter *onAir;
	QLabel *empty;
	QVBoxLayout *list;
	/* Pointers, because the audio threads write in them. */
	std::vector<std::unique_ptr<Strip>> strips;
	QTimer levelTimer;
	QTimer listTimer;

	void UpdateList();
	void AddStrip(obs_source_t *source);
	void UpdateLevels();
	void UpdateState();

public:
	SoundPanel(QWidget *parent, MasterAudio *master);
	~SoundPanel();

	/** Lets go of the sources, which are going to be destroyed. */
	void Clear();
};

} // namespace JCStream
