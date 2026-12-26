#include "MultistreamEngine.hpp"
#include "Rehearsal.hpp"

#include <OBSApp.hpp>
#include <utility/audio-encoders.hpp>

#include <obs-frontend-api.h>
#include <qt-wrappers.hpp>

#include <QDeadlineTimer>
#include <QUuid>

#include <algorithm>

#include "moc_MultistreamEngine.cpp"

extern bool EncoderAvailable(const char *encoder);

namespace JCStream {

namespace {

constexpr const char *configFile = "jc-stream/multistream.json";
constexpr const char *x264Id = "obs_x264";
constexpr int reconnectDelaySec = 2;
/* The wait between attempts never goes over 30 s, so this is roughly 20 minutes. */
constexpr int reconnectAttempts = 40;

QString ConfigPath()
{
	char path[512];
	if (GetAppConfigPath(path, sizeof(path), configFile) <= 0) {
		return QString();
	}
	return QT_UTF8(path);
}

QString DescribeError(int code, const QString &lastError)
{
	const char *text = "JCStream.Error.Unknown";
	switch (code) {
	case OBS_OUTPUT_BAD_PATH:
		text = "JCStream.Error.BadServer";
		break;
	case OBS_OUTPUT_CONNECT_FAILED:
		text = "JCStream.Error.ConnectFailed";
		break;
	case OBS_OUTPUT_INVALID_STREAM:
		text = "JCStream.Error.InvalidKey";
		break;
	case OBS_OUTPUT_DISCONNECTED:
		text = "JCStream.Error.Disconnected";
		break;
	case OBS_OUTPUT_ENCODE_ERROR:
		text = "JCStream.Error.Encoder";
		break;
	}

	QString result = QTStr(text);
	if (!lastError.isEmpty()) {
		result += "\n" + lastError;
	}
	return result;
}

} // namespace

struct MultistreamEngine::Run {
	MultistreamEngine *engine;
	QString id;
	uint64_t runId;
	bool vertical;
	State state = State::Connecting;
	bool wentLive = false;
	/* When the delayed stream starts, or ends when stopping. */
	QDeadlineTimer delayEnd{0};

	OBSServiceAutoRelease service;
	OBSOutputAutoRelease output;
	/* After the output, so that they are disconnected before it is released. */
	std::vector<OBSSignal> signalHandlers;

	uint64_t lastBytes = 0;
	int kbps = 0;
	int seconds = 0;
	double droppedPercent = 0.0;
};

MultistreamEngine::MultistreamEngine(QObject *parent) : QObject(parent)
{
	Load();

	vertical = std::make_unique<VerticalCanvas>(quality.verticalWidth, quality.VerticalHeight());
	vertical->SetFraming(framing, cropPosition);

	rehearsal = std::make_unique<Rehearsal>(this);
	connect(rehearsal.get(), &Rehearsal::Changed, this, &MultistreamEngine::StatusChanged);

	statsTimer.setInterval(1000);
	connect(&statsTimer, &QTimer::timeout, this, &MultistreamEngine::UpdateStats);
}

MultistreamEngine::~MultistreamEngine()
{
	rehearsal.reset();
	for (auto &[id, run] : runs) {
		run->signalHandlers.clear();
		obs_output_force_stop(run->output);
	}
	runs.clear();
	ReleaseIdleEncoders();
}

/* ------------------------------------------------------------------------- */
/* Settings                                                                  */

void MultistreamEngine::Load()
{
	OBSDataAutoRelease data = obs_data_create_from_json_file_safe(QT_TO_UTF8(ConfigPath()), "bak");
	if (!data) {
		return;
	}

	OBSDataAutoRelease savedQuality = obs_data_get_obj(data, "quality");
	if (savedQuality) {
		obs_data_set_default_int(savedQuality, "horizontal_kbps", quality.horizontalKbps);
		obs_data_set_default_int(savedQuality, "vertical_kbps", quality.verticalKbps);
		obs_data_set_default_int(savedQuality, "vertical_width", quality.verticalWidth);
		obs_data_set_default_int(savedQuality, "audio_kbps", quality.audioKbps);
		quality.encoder = obs_data_get_string(savedQuality, "encoder");
		quality.horizontalKbps = (int)obs_data_get_int(savedQuality, "horizontal_kbps");
		quality.verticalKbps = (int)obs_data_get_int(savedQuality, "vertical_kbps");
		quality.verticalWidth = obs_data_get_int(savedQuality, "vertical_width") == 1080 ? 1080 : 720;
		quality.audioKbps = (int)obs_data_get_int(savedQuality, "audio_kbps");
	}

	obs_data_set_default_bool(data, "crop", true);
	obs_data_set_default_double(data, "crop_position", cropPosition);
	if (!obs_data_get_bool(data, "crop")) {
		framing = Framing::Fit;
	} else if (obs_data_get_bool(data, "follow")) {
		framing = Framing::Follow;
	}
	cropPosition = obs_data_get_double(data, "crop_position");

	OBSDataArrayAutoRelease saved = obs_data_get_array(data, "destinations");
	for (size_t i = 0; i < obs_data_array_count(saved); i++) {
		OBSDataAutoRelease item = obs_data_array_item(saved, i);
		Destination destination;
		destination.id = obs_data_get_string(item, "id");
		destination.platform = obs_data_get_string(item, "platform");
		destination.name = obs_data_get_string(item, "name");
		destination.server = obs_data_get_string(item, "server");
		destination.key = obs_data_get_string(item, "key");
		destination.vertical = obs_data_get_bool(item, "vertical");
		destination.enabled = obs_data_get_bool(item, "enabled");
		destination.keyUsed = obs_data_get_bool(item, "key_used");
		if (!destination.id.isEmpty()) {
			destinations.push_back(std::move(destination));
		}
	}
}

void MultistreamEngine::Save() const
{
	OBSDataAutoRelease data = obs_data_create();

	OBSDataAutoRelease savedQuality = obs_data_create();
	obs_data_set_string(savedQuality, "encoder", QT_TO_UTF8(quality.encoder));
	obs_data_set_int(savedQuality, "horizontal_kbps", quality.horizontalKbps);
	obs_data_set_int(savedQuality, "vertical_kbps", quality.verticalKbps);
	obs_data_set_int(savedQuality, "vertical_width", quality.verticalWidth);
	obs_data_set_int(savedQuality, "audio_kbps", quality.audioKbps);
	obs_data_set_obj(data, "quality", savedQuality);

	obs_data_set_bool(data, "crop", framing != Framing::Fit);
	obs_data_set_bool(data, "follow", framing == Framing::Follow);
	obs_data_set_double(data, "crop_position", cropPosition);

	OBSDataArrayAutoRelease saved = obs_data_array_create();
	for (const Destination &destination : destinations) {
		OBSDataAutoRelease item = obs_data_create();
		obs_data_set_string(item, "id", QT_TO_UTF8(destination.id));
		obs_data_set_string(item, "platform", QT_TO_UTF8(destination.platform));
		obs_data_set_string(item, "name", QT_TO_UTF8(destination.name));
		obs_data_set_string(item, "server", QT_TO_UTF8(destination.server));
		obs_data_set_string(item, "key", QT_TO_UTF8(destination.key));
		obs_data_set_bool(item, "vertical", destination.vertical);
		obs_data_set_bool(item, "enabled", destination.enabled);
		obs_data_set_bool(item, "key_used", destination.keyUsed);
		obs_data_array_push_back(saved, item);
	}
	obs_data_set_array(data, "destinations", saved);

	if (!obs_data_save_json_safe(data, QT_TO_UTF8(ConfigPath()), "tmp", "bak")) {
		blog(LOG_ERROR, "[multistream] Could not save the destinations");
	}
}

const Destination *MultistreamEngine::Find(const QString &id) const
{
	auto it = std::find_if(destinations.begin(), destinations.end(),
			       [&](const Destination &destination) { return destination.id == id; });
	return it == destinations.end() ? nullptr : &*it;
}

void MultistreamEngine::SetDestination(Destination destination)
{
	if (destination.id.isEmpty()) {
		destination.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
	}

	errors.erase(destination.id);

	auto it = std::find_if(destinations.begin(), destinations.end(),
			       [&](const Destination &other) { return other.id == destination.id; });
	if (it == destinations.end()) {
		destinations.push_back(std::move(destination));
	} else {
		*it = std::move(destination);
	}

	Save();
	emit DestinationsChanged();
}

void MultistreamEngine::RemoveDestination(const QString &id)
{
	if (IsActive(id)) {
		return;
	}

	destinations.erase(std::remove_if(destinations.begin(), destinations.end(),
					  [&](const Destination &destination) { return destination.id == id; }),
			   destinations.end());
	errors.erase(id);
	Save();
	emit DestinationsChanged();
}

void MultistreamEngine::SetEnabled(const QString &id, bool enabled)
{
	for (Destination &destination : destinations) {
		if (destination.id == id && destination.enabled != enabled) {
			destination.enabled = enabled;
			Save();
			emit StatusChanged();
		}
	}
}

bool MultistreamEngine::SetQuality(const Quality &newQuality)
{
	if (IsActive() || IsRehearsing()) {
		return false;
	}

	quality = newQuality;
	vertical->Reset(quality.verticalWidth, quality.VerticalHeight());
	Save();
	emit FramingChanged();
	return true;
}

void MultistreamEngine::SetFraming(Framing newFraming, double position)
{
	framing = newFraming;
	cropPosition = std::clamp(position, 0.0, 1.0);
	vertical->SetFraming(framing, cropPosition);
	Save();
	emit FramingChanged();
}

/* ------------------------------------------------------------------------- */
/* Encoders                                                                  */

std::vector<const char *> MultistreamEngine::AvailableEncoders()
{
	/* Best first. The plugins only register the ones that the computer supports. */
	static constexpr const char *candidates[] = {
		"obs_nvenc_h264_tex",
		"com.apple.videotoolbox.videoencoder.ave.avc",
		"h264_texture_amf",
		"obs_qsv11_v2",
		x264Id,
	};

	std::vector<const char *> available;
	for (const char *id : candidates) {
		if (EncoderAvailable(id)) {
			available.push_back(id);
		}
	}
	return available;
}

const char *MultistreamEngine::BestEncoder()
{
	const auto available = AvailableEncoders();
	return available.empty() ? x264Id : available.front();
}

bool MultistreamEngine::FormatInUse(bool isVertical) const
{
	if (isVertical ? holdsVertical : holdsHorizontal) {
		return true;
	}
	return std::any_of(runs.begin(), runs.end(),
			   [&](const auto &entry) { return entry.second->vertical == isVertical; });
}

bool MultistreamEngine::PrepareEncoders(bool isVertical)
{
	OBSEncoderAutoRelease &encoder = isVertical ? verticalEncoder : horizontalEncoder;

	if (!encoder) {
		if (isVertical) {
			/* Picks up the frame rate of the program, which may have changed. */
			vertical->Reset(quality.verticalWidth, quality.VerticalHeight());
		}

		QByteArray id = quality.encoder.toUtf8();
		if (id.isEmpty() || !EncoderAvailable(id.constData())) {
			id = BestEncoder();
		}

		OBSDataAutoRelease settings = obs_data_create();
		obs_data_set_string(settings, "rate_control", "CBR");
		obs_data_set_int(settings, "bitrate", isVertical ? quality.verticalKbps : quality.horizontalKbps);
		/* Every platform asks for a key frame every two seconds. */
		obs_data_set_int(settings, "keyint_sec", 2);
		obs_data_set_string(settings, "profile", "high");
		if (id == x264Id) {
			obs_data_set_string(settings, "preset", "veryfast");
		}

		encoder = obs_video_encoder_create(id.constData(),
						   isVertical ? "multistream_vertical" : "multistream_horizontal",
						   settings, nullptr);
		if (!encoder) {
			return false;
		}

		video_t *video = isVertical ? vertical->Video() : obs_get_video();
		if (!video) {
			encoder = nullptr;
			return false;
		}

		const video_format format = video_output_get_format(video);
		if (format != VIDEO_FORMAT_NV12 && format != VIDEO_FORMAT_I420) {
			obs_encoder_set_preferred_video_format(encoder, VIDEO_FORMAT_NV12);
		}
		obs_encoder_set_video(encoder, video);
	}

	if (!audioEncoder) {
		OBSDataAutoRelease settings = obs_data_create();
		obs_data_set_string(settings, "rate_control", "CBR");
		obs_data_set_int(settings, "bitrate", quality.audioKbps);
		const char *id = GetSimpleAACEncoderForBitrate(quality.audioKbps);
		audioEncoder =
			obs_audio_encoder_create(id ? id : "ffmpeg_aac", "multistream_audio", settings, 0, nullptr);
		if (!audioEncoder) {
			return false;
		}
		obs_encoder_set_audio(audioEncoder, obs_get_audio());
	}

	return true;
}

void MultistreamEngine::ReleaseIdleEncoders()
{
	if (!FormatInUse(false)) {
		horizontalEncoder = nullptr;
	}
	if (!FormatInUse(true)) {
		verticalEncoder = nullptr;
	}
	if (runs.empty() && !holdsHorizontal && !holdsVertical) {
		audioEncoder = nullptr;
	}
}

bool MultistreamEngine::HoldEncoders(bool horizontal, bool isVertical)
{
	if (IsActive()) {
		return false;
	}

	if ((horizontal && !PrepareEncoders(false)) || (isVertical && !PrepareEncoders(true))) {
		ReleaseIdleEncoders();
		return false;
	}
	holdsHorizontal = horizontal;
	holdsVertical = isVertical;
	return true;
}

void MultistreamEngine::ReleaseHeldEncoders()
{
	holdsHorizontal = false;
	holdsVertical = false;
	ReleaseIdleEncoders();
}

bool MultistreamEngine::IsRehearsing() const
{
	return rehearsal && rehearsal->IsRunning();
}

/* ------------------------------------------------------------------------- */
/* Streaming                                                                 */

void MultistreamEngine::Fail(const QString &id, const QString &error)
{
	errors[id] = error;
	blog(LOG_WARNING, "[multistream] A destination could not start: %s", QT_TO_UTF8(error));
	emit StatusChanged();
}

void MultistreamEngine::Start(const QString &id)
{
	const Destination *destination = Find(id);
	if (!destination || IsActive(id) || IsRehearsing()) {
		return;
	}

	errors.erase(id);

	if (!destination->IsComplete()) {
		Fail(id, QTStr("JCStream.Error.MissingKey"));
		return;
	}

	if (!PrepareEncoders(destination->vertical)) {
		ReleaseIdleEncoders();
		Fail(id, QTStr("JCStream.Error.Encoder"));
		return;
	}

	auto run = std::make_unique<Run>();
	run->engine = this;
	run->id = id;
	run->runId = nextRunId++;
	run->vertical = destination->vertical;

	OBSDataAutoRelease serviceSettings = obs_data_create();
	obs_data_set_string(serviceSettings, "server", QT_TO_UTF8(destination->server));
	obs_data_set_string(serviceSettings, "key", QT_TO_UTF8(destination->key));
	const QString name = QStringLiteral("multistream_") + id;
	run->service = obs_service_create_private("rtmp_custom", QT_TO_UTF8(name), serviceSettings);
	run->output = obs_output_create("rtmp_output", QT_TO_UTF8(name), nullptr, nullptr);
	if (!run->service || !run->output) {
		run.reset();
		ReleaseIdleEncoders();
		Fail(id, QTStr("JCStream.Error.Unknown"));
		return;
	}

	obs_output_set_video_encoder(run->output, destination->vertical ? verticalEncoder : horizontalEncoder);
	obs_output_set_audio_encoder(run->output, audioEncoder, 0);
	obs_output_set_service(run->output, run->service);
	obs_output_set_reconnect_settings(run->output, reconnectAttempts, reconnectDelaySec);

	signal_handler_t *handler = obs_output_get_signal_handler(run->output);
	run->signalHandlers.reserve(4);
	run->signalHandlers.emplace_back(handler, "start", OutputStarted, run.get());
	run->signalHandlers.emplace_back(handler, "stop", OutputStopped, run.get());
	run->signalHandlers.emplace_back(handler, "reconnect", OutputReconnecting, run.get());
	run->signalHandlers.emplace_back(handler, "reconnect_success", OutputReconnected, run.get());

	blog(LOG_INFO, "[multistream] Starting '%s' (%s, %s)", QT_TO_UTF8(destination->name),
	     QT_TO_UTF8(destination->platform), destination->vertical ? "vertical" : "horizontal");

	const int delay = ConfiguredDelay();
	const bool preserve = config_get_bool(obs_frontend_get_profile_config(), "Output", "DelayPreserve");
	obs_output_set_delay(run->output, delay, preserve ? OBS_OUTPUT_DELAY_PRESERVE : 0);
	run->delayEnd.setRemainingTime(delay * 1000);

	if (!obs_output_start(run->output)) {
		const QString lastError = QT_UTF8(obs_output_get_last_error(run->output));
		run.reset();
		ReleaseIdleEncoders();
		Fail(id, DescribeError(OBS_OUTPUT_ENCODE_ERROR, lastError));
		return;
	}

	runs[id] = std::move(run);
	statsTimer.start();
	emit StatusChanged();
}

void MultistreamEngine::Stop(const QString &id)
{
	auto it = runs.find(id);
	if (it == runs.end() || it->second->state == State::Stopping) {
		return;
	}

	Run &run = *it->second;
	const uint32_t delay = obs_output_get_active_delay(run.output);
	/* These two cases end now. If nobody has seen the stream yet, it must not
	 * go live just to finish, and without a connection there is nothing to send. */
	const bool cut = delay > 0 && (run.state == State::Connecting || run.state == State::Reconnecting);

	run.state = State::Stopping;
	run.delayEnd.setRemainingTime(cut ? 0 : (qint64)delay * 1000);
	emit StatusChanged();
	if (cut) {
		obs_output_force_stop(run.output);
	} else {
		obs_output_stop(run.output);
	}
}

void MultistreamEngine::StopAll()
{
	std::vector<QString> ids;
	for (const auto &[id, run] : runs) {
		ids.push_back(id);
	}
	for (const QString &id : ids) {
		Stop(id);
	}
}

void MultistreamEngine::CutAll()
{
	for (auto &[id, run] : runs) {
		run->state = State::Stopping;
		run->delayEnd.setRemainingTime(0);
		obs_output_force_stop(run->output);
	}
	emit StatusChanged();
}

bool MultistreamEngine::IsFinishing() const
{
	return !runs.empty() && std::all_of(runs.begin(), runs.end(), [](const auto &entry) {
		return entry.second->state == State::Stopping && !entry.second->delayEnd.hasExpired();
	});
}

int MultistreamEngine::ConfiguredDelay()
{
	config_t *config = obs_frontend_get_profile_config();
	return config_get_bool(config, "Output", "DelayEnable") ? (int)config_get_int(config, "Output", "DelaySec") : 0;
}

/* These four are called from the threads of the output. */

void MultistreamEngine::OutputStarted(void *data, calldata_t *)
{
	auto run = static_cast<Run *>(data);
	QMetaObject::invokeMethod(
		run->engine,
		[engine = run->engine, id = run->id, runId = run->runId]() {
			engine->RunStateChanged(id, runId, State::Live);
		},
		Qt::QueuedConnection);
}

void MultistreamEngine::OutputReconnecting(void *data, calldata_t *)
{
	auto run = static_cast<Run *>(data);
	QMetaObject::invokeMethod(
		run->engine,
		[engine = run->engine, id = run->id, runId = run->runId]() {
			engine->RunStateChanged(id, runId, State::Reconnecting);
		},
		Qt::QueuedConnection);
}

void MultistreamEngine::OutputReconnected(void *data, calldata_t *)
{
	auto run = static_cast<Run *>(data);
	QMetaObject::invokeMethod(
		run->engine,
		[engine = run->engine, id = run->id, runId = run->runId]() {
			engine->RunStateChanged(id, runId, State::Live);
		},
		Qt::QueuedConnection);
}

void MultistreamEngine::OutputStopped(void *data, calldata_t *params)
{
	auto run = static_cast<Run *>(data);
	const int code = (int)calldata_int(params, "code");
	const QString lastError = QT_UTF8(calldata_string(params, "last_error"));
	QMetaObject::invokeMethod(
		run->engine,
		[engine = run->engine, id = run->id, runId = run->runId, code, lastError]() {
			engine->RunStopped(id, runId, code, lastError);
		},
		Qt::QueuedConnection);
}

MultistreamEngine::Run *MultistreamEngine::FindRun(const QString &id, uint64_t runId)
{
	auto it = runs.find(id);
	return it != runs.end() && it->second->runId == runId ? it->second.get() : nullptr;
}

void MultistreamEngine::RunStateChanged(const QString &id, uint64_t runId, State state)
{
	Run *run = FindRun(id, runId);
	if (!run || run->state == State::Stopping) {
		return;
	}

	run->state = state;
	if (state == State::Live && !run->wentLive) {
		run->wentLive = true;
		for (Destination &destination : destinations) {
			if (destination.id == id && !destination.keyUsed) {
				destination.keyUsed = true;
				Save();
			}
		}
	}
	emit StatusChanged();
}

void MultistreamEngine::RunStopped(const QString &id, uint64_t runId, int code, const QString &lastError)
{
	Run *run = FindRun(id, runId);
	if (!run) {
		return;
	}

	/* Losing the connection while saying goodbye is not worth an error. */
	const bool requested = run->state == State::Stopping;
	runs.erase(id);
	ReleaseIdleEncoders();
	if (runs.empty()) {
		statsTimer.stop();
	}

	if (code != OBS_OUTPUT_SUCCESS && !requested) {
		Fail(id, DescribeError(code, lastError));
		return;
	}
	emit StatusChanged();
}

void MultistreamEngine::UpdateStats()
{
	for (auto &[id, run] : runs) {
		const uint64_t bytes = obs_output_get_total_bytes(run->output);
		/* The counter starts again after a reconnection. */
		run->kbps = bytes >= run->lastBytes ? (int)((bytes - run->lastBytes) * 8 / 1000) : 0;
		run->lastBytes = bytes;
		run->seconds += run->wentLive ? 1 : 0;

		const int total = obs_output_get_total_frames(run->output);
		const int dropped = obs_output_get_frames_dropped(run->output);
		run->droppedPercent = total > 0 ? 100.0 * dropped / total : 0.0;
	}
	emit StatusChanged();
}

Status MultistreamEngine::GetStatus(const QString &id) const
{
	Status status;

	auto run = runs.find(id);
	if (run != runs.end()) {
		status.state = run->second->state;
		status.kbps = run->second->kbps;
		status.seconds = run->second->seconds;
		status.droppedPercent = run->second->droppedPercent;
		if (status.state == State::Connecting || status.state == State::Stopping) {
			status.remaining = (int)((run->second->delayEnd.remainingTime() + 999) / 1000);
		}
		return status;
	}

	auto error = errors.find(id);
	if (error != errors.end()) {
		status.state = State::Error;
		status.error = error->second;
	}
	return status;
}

} // namespace JCStream
