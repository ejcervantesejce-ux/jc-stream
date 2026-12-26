#pragma once

#include <jc-audio-settings.h>
#include <obs.hpp>

#include <QScrollArea>
#include <QTimer>

#include <functional>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGridLayout;
class QLabel;
class QProgressBar;

namespace JCStream {

class EqualizerGraph;

/** The settings of the "JC Audio" filter, instead of the usual list of properties. */
class AudioFilterView : public QScrollArea {
	Q_OBJECT

public:
	/** Saves the change so that it can be undone: filter, settings before and settings after. */
	using Commit = std::function<void(obs_source_t *, obs_data_t *, obs_data_t *)>;

private:
	OBSSource filter;
	Commit commit;
	OBSSignal updateSignal;

	jc_strip_settings settings = {};
	/** The settings before the change that is being made. */
	OBSDataAutoRelease before;
	bool loading = false;

	QComboBox *preset;
	QLabel *presetHelp;
	EqualizerGraph *graph;
	QCheckBox *equalizer;
	QLabel *bandName;
	QDoubleSpinBox *bandFreq;
	QDoubleSpinBox *bandGain;
	QDoubleSpinBox *bandQ;
	QLabel *levels;
	QProgressBar *gateMeter;
	QProgressBar *deesserMeter;
	QProgressBar *compressorMeter;
	std::vector<std::function<void()>> refreshers;

	QTimer timer;
	int silentReads = 0;

	QCheckBox *AddSwitch(QGridLayout *grid, int row, const char *text, bool jc_strip_settings::*field);
	void AddNumber(QGridLayout *grid, int row, int column, const char *text, double jc_strip_settings::*field,
		       double low, double high, double step, const char *suffix, int decimals = 0);
	QDoubleSpinBox *CreateSpin(double low, double high, double step, const QString &suffix, int decimals);
	QProgressBar *CreateMeter();

	void BandEdited();
	void ShowBand();
	void Show();
	/** Applies the settings. They can be undone together until "Finish". */
	void Apply(const char *presetId = JC_CUSTOM_PRESET);
	void Finish();
	void ApplyPreset();
	void ReadLevels();

	static void Updated(void *data, calldata_t *);

public:
	AudioFilterView(QWidget *parent, OBSSource filter, Commit commit);
	~AudioFilterView();

	static bool Supports(obs_source_t *filter);
	bool IsFilter(obs_source_t *other) const { return filter == other; }

public slots:
	/** Reads the settings again. */
	void Reload();
};

} // namespace JCStream
