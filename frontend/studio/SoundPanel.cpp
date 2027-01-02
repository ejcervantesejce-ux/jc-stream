#include "SoundPanel.hpp"
#include "Look.hpp"

#include <audio/MasterAudio.hpp>
#include <audio/MasterDock.hpp>

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "moc_SoundPanel.cpp"

namespace JCStream {

namespace {

constexpr float floorLevel = -60.0f;
constexpr float yellowLevel = -20.0f;
constexpr float redLevel = -9.0f;
constexpr int levelInterval = 50;
constexpr int listInterval = 1000;
constexpr float fallPerRead = 1.2f;
constexpr int sliderSteps = 1000;

/** Whether the mixer of OBS would show it. */
bool IsListed(obs_source_t *source)
{
	if ((obs_source_get_output_flags(source) & OBS_SOURCE_AUDIO) == 0 || !obs_source_active(source) ||
	    !obs_source_audio_active(source)) {
		return false;
	}
	OBSDataAutoRelease settings = obs_source_get_private_settings(source);
	return !obs_data_get_bool(settings, "mixer_hidden");
}

} // namespace

SoundMeter::SoundMeter(QWidget *parent) : QWidget(parent)
{
	setFixedHeight(9);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void SoundMeter::SetLevel(float decibels)
{
	const float next = std::max({decibels, level - fallPerRead, floorLevel});
	if (std::abs(next - level) > 0.05f) {
		level = next;
		update();
	}
}

void SoundMeter::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	QPainterPath clip;
	clip.addRoundedRect(rect(), 3, 3);
	painter.setClipPath(clip);

	const auto position = [this](float decibels) {
		return (double)width() * std::clamp((decibels - floorLevel) / -floorLevel, 0.0f, 1.0f);
	};
	struct Zone {
		float from, to;
		QColor color;
	};
	const Zone zones[] = {{floorLevel, yellowLevel, "#4f9e55"},
			      {yellowLevel, redLevel, "#c9973a"},
			      {redLevel, 0.0f, "#b8403a"}};
	const double end = position(level);
	for (const Zone &zone : zones) {
		const double left = position(zone.from);
		const double right = position(zone.to);
		QColor dark = zone.color;
		dark.setAlphaF(0.22f);
		painter.fillRect(QRectF(left, 0, right - left, height()), dark);
		if (end > left) {
			painter.fillRect(QRectF(left, 0, std::min(right, end) - left, height()), zone.color);
		}
	}
}

SoundPanel::Strip::~Strip()
{
	obs_volmeter_destroy(volmeter);
	obs_fader_destroy(fader);
}

SoundPanel::SoundPanel(QWidget *parent, MasterAudio *master_) : QWidget(parent), master(master_)
{
	state = Look::Label(this, "muted");

	auto header = new QHBoxLayout;
	header->addWidget(Look::Label(this, "title", QTStr("JCStream.Studio.Sound")));
	header->addStretch();
	header->addWidget(state);

	onAir = new SoundMeter(this);
	onAir->setToolTip(QTStr("JCStream.Master.Help"));

	empty = Look::Label(this, "muted", QTStr("JCStream.Studio.Sound.Empty"));
	empty->setWordWrap(true);

	auto content = new QWidget(this);
	list = new QVBoxLayout(content);
	list->setContentsMargins(0, 6, 4, 0);
	list->setSpacing(12);
	list->addWidget(empty);
	list->addStretch();

	auto scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);
	content->setAutoFillBackground(false);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(5);
	layout->addLayout(header);
	layout->addWidget(Look::Label(this, "muted", QTStr("JCStream.Studio.Sound.OnAir")));
	layout->addWidget(onAir);
	layout->addWidget(scroll, 1);

	connect(&levelTimer, &QTimer::timeout, this, &SoundPanel::UpdateLevels);
	levelTimer.start(levelInterval);
	connect(&listTimer, &QTimer::timeout, this, &SoundPanel::UpdateList);
	listTimer.start(listInterval);
	UpdateList();
}

SoundPanel::~SoundPanel() = default;

void SoundPanel::Clear()
{
	for (auto &strip : strips) {
		delete strip->widget;
	}
	strips.clear();
}

void SoundPanel::AddStrip(obs_source_t *source)
{
	auto strip = std::make_unique<Strip>();
	Strip *raw = strip.get();
	raw->source = OBSGetWeakRef(source);
	raw->uuid = QT_UTF8(obs_source_get_uuid(source));
	raw->widget = new QWidget(list->parentWidget());

	raw->name = Look::Label(raw->widget, "strong");
	raw->name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	raw->listen = Look::IconButton(raw->widget, "headphones", QTStr("JCStream.Studio.Sound.Listen"));
	raw->listen->setCheckable(true);
	raw->mute = Look::IconButton(raw->widget, "volume-2", QTStr("JCStream.Studio.Sound.Mute"));
	raw->mute->setCheckable(true);
	QIcon muteIcon;
	for (const qreal ratio : {1.0, 2.0}) {
		muteIcon.addPixmap(Look::Pixmap("volume-2", Look::text, 24, ratio), QIcon::Normal, QIcon::Off);
		muteIcon.addPixmap(Look::Pixmap("volume-x", Look::warning, 24, ratio), QIcon::Normal, QIcon::On);
	}
	raw->mute->setIcon(muteIcon);
	raw->meter = new SoundMeter(raw->widget);
	raw->slider = new QSlider(Qt::Horizontal, raw->widget);
	raw->slider->setRange(0, sliderSteps);
	raw->slider->setAccessibleName(QT_UTF8(obs_source_get_name(source)));

	auto header = new QHBoxLayout;
	header->setSpacing(2);
	header->addWidget(raw->name, 1);
	header->addWidget(raw->listen);
	header->addWidget(raw->mute);
	auto layout = new QVBoxLayout(raw->widget);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(4);
	layout->addLayout(header);
	layout->addWidget(raw->meter);
	layout->addWidget(raw->slider);

	raw->fader = obs_fader_create(OBS_FADER_LOG);
	obs_fader_attach_source(raw->fader, source);
	raw->volmeter = obs_volmeter_create(OBS_FADER_LOG);
	obs_volmeter_add_callback(
		raw->volmeter,
		[](void *param, const float *, const float peak[MAX_AUDIO_CHANNELS], const float *) {
			auto strip = static_cast<Strip *>(param);
			float highest = -100.0f;
			for (int i = 0; i < MAX_AUDIO_CHANNELS; i++) {
				if (std::isfinite(peak[i])) {
					highest = std::max(highest, peak[i]);
				}
			}
			strip->peak = std::max(highest, strip->peak.load());
		},
		raw);
	obs_volmeter_attach_source(raw->volmeter, source);

	connect(raw->slider, &QSlider::valueChanged, raw->widget,
		[raw](int value) { obs_fader_set_deflection(raw->fader, (float)value / sliderSteps); });
	connect(raw->mute, &QPushButton::clicked, raw->widget, [raw](bool muted) {
		if (OBSSource source = OBSGetStrongRef(raw->source)) {
			obs_source_set_muted(source, muted);
		}
	});
	connect(raw->listen, &QPushButton::clicked, raw->widget, [raw](bool listen) {
		if (OBSSource source = OBSGetStrongRef(raw->source)) {
			obs_source_set_monitoring_enabled(source, listen);
		}
	});

	list->insertWidget(list->count() - 1, raw->widget);
	strips.push_back(std::move(strip));
}

void SoundPanel::UpdateList()
{
	std::vector<OBSSource> sources;
	obs_enum_sources(
		[](void *param, obs_source_t *source) {
			if (IsListed(source)) {
				static_cast<std::vector<OBSSource> *>(param)->emplace_back(source);
			}
			return true;
		},
		&sources);

	const auto isGone = [&sources](const std::unique_ptr<Strip> &strip) {
		return std::none_of(sources.begin(), sources.end(), [&strip](const OBSSource &source) {
			return strip->uuid == QT_UTF8(obs_source_get_uuid(source));
		});
	};
	for (auto it = strips.begin(); it != strips.end();) {
		if (isGone(*it)) {
			delete (*it)->widget;
			it = strips.erase(it);
		} else {
			++it;
		}
	}
	for (const OBSSource &source : sources) {
		const QString uuid = QT_UTF8(obs_source_get_uuid(source));
		if (std::none_of(strips.begin(), strips.end(),
				 [&uuid](const std::unique_ptr<Strip> &strip) { return strip->uuid == uuid; })) {
			AddStrip(source);
		}
	}

	/* They can also change in the mixer, in the settings or with a shortcut. */
	for (const auto &strip : strips) {
		OBSSource source = OBSGetStrongRef(strip->source);
		if (!source) {
			continue;
		}
		const QString name = QT_UTF8(obs_source_get_name(source));
		strip->name->setText(strip->name->fontMetrics().elidedText(name, Qt::ElideRight,
									   std::max(strip->name->width(), 60)));
		strip->name->setToolTip(name);
		strip->mute->setChecked(obs_source_muted(source));
		strip->listen->setChecked(obs_source_get_monitoring_enabled(source));
		if (!strip->slider->isSliderDown()) {
			const QSignalBlocker blocker(strip->slider);
			strip->slider->setValue(qRound(obs_fader_get_deflection(strip->fader) * sliderSteps));
		}
	}
	empty->setVisible(strips.empty());
	UpdateState();
}

void SoundPanel::UpdateLevels()
{
	const float peak = master->TakePeak();
	onAir->SetLevel(peak > 0.0f ? 20.0f * std::log10(peak) : -100.0f);
	for (const auto &strip : strips) {
		strip->meter->SetLevel(strip->peak.exchange(-100.0f));
	}
}

void SoundPanel::UpdateState()
{
	const double loudness = master->ShortTerm();
	const char *text = "JCStream.Studio.Sound.Good";
	const char *kind = "good";
	if (master->IsMuted()) {
		text = "JCStream.Studio.Sound.Muted";
		kind = "warn";
	} else if (loudness <= floorLevel) {
		text = "JCStream.Studio.Sound.None";
		kind = "warn";
	} else if (loudness < LoudnessBar::low) {
		text = "JCStream.Studio.Sound.Low";
		kind = "warn";
	} else if (loudness > LoudnessBar::high) {
		text = "JCStream.Studio.Sound.High";
		kind = "bad";
	}
	state->setText(QTStr(text));
	Look::SetKind(state, kind);
}

} // namespace JCStream
