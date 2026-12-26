#include "AudioFilterView.hpp"
#include "EqualizerGraph.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QProgressBar>
#include <QSignalBlocker>

#include "moc_AudioFilterView.cpp"

namespace JCStream {

namespace {

constexpr int levelsInterval = 50;
/** Reads without sound before the meters go back to zero. */
constexpr int maxSilentReads = 10;
constexpr int meterRange = 20;

QString PresetText(const char *id, const char *suffix = "")
{
	return QTStr(QStringLiteral("JCStream.Audio.Preset.%1%2").arg(id, suffix).toUtf8().constData());
}

} // namespace

bool AudioFilterView::Supports(obs_source_t *filter)
{
	return strcmp(obs_source_get_unversioned_id(filter), JC_AUDIO_FILTER_ID) == 0;
}

AudioFilterView::AudioFilterView(QWidget *parent, OBSSource filter_, Commit commit_)
	: QScrollArea(parent),
	  filter(std::move(filter_)),
	  commit(std::move(commit_))
{
	setWidgetResizable(true);
	setFrameShape(QFrame::NoFrame);

	auto content = new QWidget(this);
	auto layout = new QVBoxLayout(content);
	layout->setContentsMargins(6, 6, 6, 6);
	setWidget(content);

	auto presetRow = new QHBoxLayout;
	auto presetLabel = new QLabel(QTStr("JCStream.Audio.Preset"), this);
	preset = new QComboBox(this);
	for (const jc_preset &option : jc_presets) {
		preset->addItem(PresetText(option.id), QString(option.id));
	}
	preset->addItem(PresetText(JC_CUSTOM_PRESET), QStringLiteral(JC_CUSTOM_PRESET));
	presetLabel->setBuddy(preset);
	connect(preset, &QComboBox::activated, this, &AudioFilterView::ApplyPreset);
	levels = new QLabel(this);
	levels->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	presetRow->addWidget(presetLabel);
	presetRow->addWidget(preset);
	presetRow->addWidget(levels, 1);
	layout->addLayout(presetRow);

	presetHelp = new QLabel(this);
	presetHelp->setWordWrap(true);
	setClasses(presetHelp, "text-muted");
	layout->addWidget(presetHelp);

	graph = new EqualizerGraph(this);
	layout->addWidget(graph, 1);
	connect(graph, &EqualizerGraph::BandSelected, this, &AudioFilterView::ShowBand);
	connect(graph, &EqualizerGraph::BandChanged, this, [this](int band, jc_band value) {
		settings.bands[band] = value;
		Apply();
	});
	connect(graph, &EqualizerGraph::BandCommitted, this, &AudioFilterView::Finish);

	auto bandRow = new QHBoxLayout;
	equalizer = new QCheckBox(QTStr("JCStream.Audio.Equalizer"), this);
	connect(equalizer, &QCheckBox::toggled, this, [this](bool on) {
		if (!loading) {
			settings.eq = on;
			Apply();
			Finish();
		}
	});
	bandName = new QLabel(this);
	bandFreq = CreateSpin(EqualizerGraph::minFreq, EqualizerGraph::maxFreq, 10.0, " Hz", 0);
	bandGain = CreateSpin(-EqualizerGraph::maxGain, EqualizerGraph::maxGain, 0.5, " dB", 1);
	bandQ = CreateSpin(EqualizerGraph::minQ, EqualizerGraph::maxQ, 0.1, "", 2);
	bandQ->setPrefix(QTStr("JCStream.Audio.Width") + " ");
	bandQ->setToolTip(QTStr("JCStream.Audio.Width.Help"));
	for (QDoubleSpinBox *spin : {bandFreq, bandGain, bandQ}) {
		connect(spin, &QDoubleSpinBox::valueChanged, this, &AudioFilterView::BandEdited);
	}
	bandRow->addWidget(equalizer);
	bandRow->addStretch();
	bandRow->addWidget(bandName);
	bandRow->addWidget(bandFreq);
	bandRow->addWidget(bandGain);
	bandRow->addWidget(bandQ);
	layout->addLayout(bandRow);

	auto grid = new QGridLayout;
	grid->setHorizontalSpacing(10);
	grid->setColumnStretch(5, 1);
	layout->addLayout(grid);

	AddSwitch(grid, 0, "JCStream.Audio.LowCut", &jc_strip_settings::low_cut);
	AddNumber(grid, 0, 1, "JCStream.Audio.From", &jc_strip_settings::low_cut_freq, 20, 400, 5, " Hz");

	AddSwitch(grid, 1, "JCStream.Audio.Gate", &jc_strip_settings::gate);
	AddNumber(grid, 1, 1, "JCStream.Audio.Below", &jc_strip_settings::gate_threshold, -80, -10, 1, " dB");
	AddNumber(grid, 1, 3, "JCStream.Audio.TurnDown", &jc_strip_settings::gate_range, 3, 60, 1, " dB");
	grid->addWidget(gateMeter = CreateMeter(), 1, 5);

	AddSwitch(grid, 2, "JCStream.Audio.Deesser", &jc_strip_settings::deesser);
	AddNumber(grid, 2, 1, "JCStream.Audio.Above", &jc_strip_settings::deesser_threshold, -60, 0, 1, " dB");
	AddNumber(grid, 2, 3, "JCStream.Audio.In", &jc_strip_settings::deesser_freq, 3000, 12000, 100, " Hz");
	grid->addWidget(deesserMeter = CreateMeter(), 2, 5);

	AddSwitch(grid, 3, "JCStream.Audio.Compressor", &jc_strip_settings::compressor);
	AddNumber(grid, 3, 1, "JCStream.Audio.Above", &jc_strip_settings::threshold, -60, 0, 1, " dB");
	AddNumber(grid, 3, 3, "JCStream.Audio.Ratio", &jc_strip_settings::ratio, 1, 20, 0.1, ":1", 1);
	grid->addWidget(compressorMeter = CreateMeter(), 3, 5);
	AddNumber(grid, 4, 1, "JCStream.Audio.Attack", &jc_strip_settings::attack, 0.5, 200, 1, " ms", 1);
	AddNumber(grid, 4, 3, "JCStream.Audio.Release", &jc_strip_settings::release, 20, 2000, 10, " ms");
	AddNumber(grid, 5, 1, "JCStream.Audio.Knee", &jc_strip_settings::knee, 0, 24, 1, " dB");
	AddNumber(grid, 5, 3, "JCStream.Audio.OutputGain", &jc_strip_settings::output_gain, -24, 24, 0.5, " dB", 1);

	updateSignal.Connect(obs_source_get_signal_handler(filter), "update_properties", Updated, this);

	timer.setInterval(levelsInterval);
	connect(&timer, &QTimer::timeout, this, &AudioFilterView::ReadLevels);
	timer.start();

	Reload();
	ReadLevels();
}

AudioFilterView::~AudioFilterView()
{
	updateSignal.Disconnect();
	Finish();
}

QDoubleSpinBox *AudioFilterView::CreateSpin(double low, double high, double step, const QString &suffix, int decimals)
{
	auto spin = new QDoubleSpinBox(this);
	spin->setDecimals(decimals);
	spin->setRange(low, high);
	spin->setSingleStep(step);
	spin->setSuffix(suffix);
	spin->setKeyboardTracking(false);
	/* The wheel is for moving through the window. */
	spin->setFocusPolicy(Qt::StrongFocus);
	return spin;
}

QProgressBar *AudioFilterView::CreateMeter()
{
	auto meter = new QProgressBar(this);
	meter->setRange(0, meterRange * 10);
	meter->setMinimumWidth(110);
	meter->setMaximumHeight(18);
	meter->setAlignment(Qt::AlignCenter);
	meter->setToolTip(QTStr("JCStream.Audio.Meter.Help"));
	return meter;
}

QCheckBox *AudioFilterView::AddSwitch(QGridLayout *grid, int row, const char *text, bool jc_strip_settings::*field)
{
	auto box = new QCheckBox(QTStr(text), this);
	box->setToolTip(QTStr((QByteArray(text) + ".Help").constData()));
	grid->addWidget(box, row, 0);
	connect(box, &QCheckBox::toggled, this, [this, field](bool on) {
		if (!loading) {
			settings.*field = on;
			Apply();
			Finish();
		}
	});
	refreshers.push_back([this, box, field]() { box->setChecked(settings.*field); });
	return box;
}

void AudioFilterView::AddNumber(QGridLayout *grid, int row, int column, const char *text,
				double jc_strip_settings::*field, double low, double high, double step,
				const char *suffix, int decimals)
{
	auto label = new QLabel(QTStr(text), this);
	label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	QDoubleSpinBox *spin = CreateSpin(low, high, step, suffix, decimals);
	label->setBuddy(spin);
	grid->addWidget(label, row, column);
	grid->addWidget(spin, row, column + 1);
	connect(spin, &QDoubleSpinBox::valueChanged, this, [this, field](double value) {
		if (!loading) {
			settings.*field = value;
			Apply();
			Finish();
		}
	});
	refreshers.push_back([this, spin, field]() { spin->setValue(settings.*field); });
}

void AudioFilterView::BandEdited()
{
	if (loading) {
		return;
	}
	settings.bands[graph->Selected()] = {bandFreq->value(), bandGain->value(), bandQ->value()};
	Apply();
	Finish();
}

void AudioFilterView::ShowBand()
{
	const int band = graph->Selected();
	const jc_band &value = settings.bands[band];
	const QSignalBlocker blockFreq(bandFreq), blockGain(bandGain), blockQ(bandQ);

	bandName->setText(QTStr("JCStream.Audio.Band").arg(band + 1));
	bandFreq->setValue(value.freq);
	bandGain->setValue(value.gain);
	bandQ->setValue(value.q);
	for (QDoubleSpinBox *spin : {bandFreq, bandGain, bandQ}) {
		spin->setEnabled(settings.eq);
	}
}

void AudioFilterView::Show()
{
	loading = true;
	OBSDataAutoRelease data = obs_source_get_settings(filter);
	const QString id = QT_UTF8(obs_data_get_string(data, "preset"));
	preset->setCurrentIndex(preset->findData(id));
	presetHelp->setText(preset->currentIndex() >= 0 ? PresetText(id.toUtf8().constData(), ".Help") : QString());

	equalizer->setChecked(settings.eq);
	for (const auto &refresh : refreshers) {
		refresh();
	}
	graph->SetSettings(settings);
	ShowBand();
	loading = false;
}

void AudioFilterView::Apply(const char *presetId)
{
	OBSDataAutoRelease current = obs_source_get_settings(filter);
	if (!before) {
		before = obs_data_create();
		obs_data_apply(before, current);
	}

	OBSDataAutoRelease data = obs_data_create();
	jc_settings_save(data, &settings);
	obs_data_set_string(data, "preset", presetId);
	obs_source_update(filter, data);
	Show();
}

void AudioFilterView::Finish()
{
	if (!before) {
		return;
	}
	OBSDataAutoRelease previous = before.Get();
	obs_data_addref(previous);
	before = nullptr;

	OBSDataAutoRelease current = obs_source_get_settings(filter);
	commit(filter, previous, current);
}

void AudioFilterView::ApplyPreset()
{
	const QByteArray id = preset->currentData().toString().toUtf8();
	const jc_preset *chosen = jc_find_preset(id.constData());
	if (!chosen) {
		/* "Custom" is only a name for the changes of the user: there is nothing to apply. */
		Show();
		return;
	}
	settings = chosen->settings;
	Apply(id.constData());
	Finish();
}

void AudioFilterView::Reload()
{
	OBSDataAutoRelease data = obs_source_get_settings(filter);
	settings = jc_settings_load(data);
	Show();
}

void AudioFilterView::Updated(void *data, calldata_t *)
{
	QMetaObject::invokeMethod(static_cast<AudioFilterView *>(data), &AudioFilterView::Reload, Qt::QueuedConnection);
}

void AudioFilterView::ReadLevels()
{
	calldata_t data = {};
	proc_handler_call(obs_source_get_proc_handler(filter), JC_AUDIO_LEVELS_PROC, &data);
	const bool fresh = calldata_bool(&data, "fresh");
	const double input = calldata_float(&data, "input");
	const double output = calldata_float(&data, "output");
	const double gate = calldata_float(&data, "gate");
	const double deesser = calldata_float(&data, "deesser");
	const double compressor = calldata_float(&data, "compressor");
	calldata_free(&data);

	silentReads = fresh ? 0 : silentReads + 1;
	if (!fresh && silentReads != maxSilentReads && levels->text().size()) {
		return;
	}

	const bool sound = fresh && input > -80.0;
	levels->setText(sound ? QTStr("JCStream.Audio.Levels")
					.arg(QString::number(input, 'f', 0), QString::number(output, 'f', 0))
			      : QTStr("JCStream.Audio.NoSound"));

	const auto show = [sound](QProgressBar *meter, double gain) {
		const double reduction = sound ? std::max(-gain, 0.0) : 0.0;
		meter->setValue((int)(std::min(reduction, (double)meterRange) * 10.0));
		meter->setFormat(reduction >= 0.1 ? QStringLiteral("−%1 dB").arg(reduction, 0, 'f', 1)
						  : QStringLiteral("0 dB"));
	};
	show(gateMeter, gate);
	show(deesserMeter, deesser);
	show(compressorMeter, compressor);
}

} // namespace JCStream
