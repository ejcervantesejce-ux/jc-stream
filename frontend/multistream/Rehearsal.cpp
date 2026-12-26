#include "Rehearsal.hpp"
#include "MultistreamEngine.hpp"

#include <OBSApp.hpp>

#include <obs-frontend-api.h>
#include <qt-wrappers.hpp>
#include <util/platform.h>

#include <QDateTime>
#include <QDir>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "moc_Rehearsal.cpp"

namespace JCStream {

namespace {

constexpr const char *folderName = "jc-stream/ensayo";
/* Opening the encoders can hold the video for a moment, which says nothing about how the rest will go. */
constexpr int settleSeconds = 3;
constexpr uint64_t spareDiskBytes = 1000ull * 1000 * 1000;
/* Quieter than this is a pause and does not count for the average level. */
constexpr float pauseLevel = 0.00316f; /* -50 dBFS */

QString Folder()
{
	char path[512];
	return GetAppConfigPath(path, sizeof(path), folderName) > 0 ? QT_UTF8(path) : QString();
}

double Decibels(double level)
{
	return level > 0.00001 ? 20.0 * std::log10(level) : -100.0;
}

template<typename Count> double LostPercent(const Count &start, uint32_t total, uint32_t lost)
{
	return total > start.total ? 100.0 * (lost - start.lost) / (total - start.total) : 0.0;
}

} // namespace

Rehearsal::Rehearsal(MultistreamEngine *engine_) : engine(engine_)
{
	timer.setInterval(1000);
	connect(&timer, &QTimer::timeout, this, &Rehearsal::Tick);
	connect(&speedTest, &SpeedTest::Finished, this, [this](int kbps) { measurements.uploadKbps = kbps; });
}

Rehearsal::~Rehearsal()
{
	Listen(false);
	Discard();
}

QString Rehearsal::Start()
{
	if (running) {
		return {};
	}
	if (engine->IsActive() || obs_frontend_streaming_active()) {
		return QTStr("JCStream.Rehearsal.Error.Live");
	}

	/* The formats that would go live, or both if there are no platforms yet. */
	bool wantHorizontal = false;
	bool wantVertical = false;
	for (const Destination &destination : engine->Destinations()) {
		if (destination.enabled) {
			(destination.vertical ? wantVertical : wantHorizontal) = true;
		}
	}
	if (!wantHorizontal && !wantVertical) {
		wantHorizontal = wantVertical = true;
	}

	const Quality &quality = engine->GetQuality();
	const uint64_t kbps = (wantHorizontal ? quality.horizontalKbps + quality.audioKbps : 0) +
			      (wantVertical ? quality.verticalKbps + quality.audioKbps : 0);
	const QDir folder(Folder());
	if (Folder().isEmpty() || !folder.mkpath(".")) {
		return QTStr("JCStream.Rehearsal.Error.Folder");
	}
	/* A video that is still open in a player cannot be deleted on Windows: it goes the next time. */
	for (const QString &file : folder.entryList({"ensayo-*.mp4"}, QDir::Files)) {
		QFile::remove(folder.filePath(file));
	}
	if (os_get_free_disk_space(QT_TO_UTF8(folder.path())) < kbps * 1000 / 8 * maxSeconds + spareDiskBytes) {
		return QTStr("JCStream.Rehearsal.Error.Disk");
	}

	if (!engine->HoldEncoders(wantHorizontal, wantVertical)) {
		return QTStr("JCStream.Error.Encoder");
	}

	runId++;
	pending = 0;
	measurements = Measurements();
	const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
	horizontalPath = wantHorizontal ? folder.filePath(QStringLiteral("ensayo-horizontal-%1.mp4").arg(stamp))
					: QString();
	verticalPath = wantVertical ? folder.filePath(QStringLiteral("ensayo-vertical-%1.mp4").arg(stamp)) : QString();

	if (wantHorizontal) {
		horizontal = Record(false, horizontalPath);
	}
	if (wantVertical && (horizontal || !wantHorizontal)) {
		vertical = Record(true, verticalPath);
	}
	if ((wantHorizontal && !horizontal) || (wantVertical && !vertical)) {
		Discard();
		return QTStr("JCStream.Error.Encoder");
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi)) {
		measurements.width = (int)ovi.output_width;
		measurements.height = (int)ovi.output_height;
		measurements.fps = double(ovi.fps_num) / double(ovi.fps_den);
	}
	measurements.horizontal = wantHorizontal;
	measurements.vertical = wantVertical;

	const obs_encoder_t *encoder = engine->VideoEncoder(!wantHorizontal);
	const auto isSoftware = [](const char *id) {
		return strcmp(id, "obs_x264") == 0;
	};
	measurements.softwareEncoder = isSoftware(obs_encoder_get_id(encoder));
	measurements.hardwareAvailable = !isSoftware(MultistreamEngine::BestEncoder());

	running = true;
	CountFromHere();
	Listen(true);
	timer.start();
	speedTest.Start();
	blog(LOG_INFO, "[rehearsal] Started. Nothing is sent to any platform");
	emit Changed();
	return {};
}

std::unique_ptr<Rehearsal::Recording> Rehearsal::Record(bool isVertical, const QString &path)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "path", QT_TO_UTF8(path));

	auto recording = std::make_unique<Recording>();
	recording->rehearsal = this;
	recording->runId = runId;
	recording->output = obs_output_create(
		"ffmpeg_muxer", isVertical ? "rehearsal_vertical" : "rehearsal_horizontal", settings, nullptr);
	if (!recording->output) {
		return nullptr;
	}

	obs_output_set_video_encoder(recording->output, engine->VideoEncoder(isVertical));
	obs_output_set_audio_encoder(recording->output, engine->AudioEncoder(), 0);
	recording->stopped.Connect(obs_output_get_signal_handler(recording->output), "stop", RecordingStopped,
				   recording.get());
	if (!obs_output_start(recording->output)) {
		const char *error = obs_output_get_last_error(recording->output);
		blog(LOG_WARNING, "[rehearsal] Could not record: %s", error ? error : "unknown error");
		return nullptr;
	}
	pending++;
	return recording;
}

void Rehearsal::Stop()
{
	if (!running || stopping) {
		return;
	}

	Measure();
	stopping = true;
	timer.stop();
	speedTest.Cancel();
	Listen(false);
	emit Changed();

	for (Recording *recording : {horizontal.get(), vertical.get()}) {
		if (recording) {
			obs_output_stop(recording->output);
		}
	}
	if (pending <= 0) {
		Finish();
	}
}

/* Called from the threads of the output. */
void Rehearsal::RecordingStopped(void *data, calldata_t *params)
{
	auto recording = static_cast<Recording *>(data);
	recording->ended = true;
	const int code = (int)calldata_int(params, "code");
	const QString lastError = QT_UTF8(calldata_string(params, "last_error"));
	QMetaObject::invokeMethod(
		recording->rehearsal,
		[rehearsal = recording->rehearsal, id = recording->runId, code, lastError]() {
			rehearsal->RecordingFinished(id, code, lastError);
		},
		Qt::QueuedConnection);
}

void Rehearsal::RecordingFinished(uint64_t id, int code, const QString &lastError)
{
	if (!running || id != runId) {
		return;
	}

	pending--;
	if (code != OBS_OUTPUT_SUCCESS) {
		blog(LOG_WARNING, "[rehearsal] A recording stopped with code %d: %s", code, QT_TO_UTF8(lastError));
		measurements.error = QTStr(code == OBS_OUTPUT_NO_SPACE ? "JCStream.Rehearsal.Error.Disk"
								       : "JCStream.Rehearsal.Error.Recording");
	}

	if (!stopping) {
		/* One of the two failed, so there is no point in going on. */
		Stop();
	} else if (pending <= 0) {
		Finish();
	}
}

void Rehearsal::Finish()
{
	Discard();
	blog(LOG_INFO,
	     "[rehearsal] Finished after %d s: %.1f%% late and %.1f%% skipped frames, sound %.1f dBFS (peaks %.1f and "
	     "%.1f)",
	     measurements.seconds, measurements.lateFrames, measurements.skippedFrames, measurements.level,
	     measurements.leftPeak, measurements.rightPeak);
	emit Changed();
	emit Finished();
}

void Rehearsal::Discard()
{
	for (std::unique_ptr<Recording> *recording : {&horizontal, &vertical}) {
		if (*recording) {
			(*recording)->stopped.Disconnect();
			/* Stopping it again once it has ended would leave its release waiting forever. */
			if (!(*recording)->ended) {
				obs_output_force_stop((*recording)->output);
			}
			recording->reset();
		}
	}
	timer.stop();
	pending = 0;
	running = false;
	stopping = false;
	engine->ReleaseHeldEncoders();
}

/* ------------------------------------------------------------------------- */
/* Measurements                                                              */

void Rehearsal::Listen(bool listen)
{
	if (listen == listening) {
		return;
	}
	listening = listen;

	if (!listen) {
		obs_remove_raw_audio_callback(0, AudioReceived, this);
		return;
	}

	obs_audio_info info;
	if (!obs_get_audio_info(&info)) {
		listening = false;
		return;
	}

	channels = std::min<size_t>(get_audio_channels(info.speakers), 2);
	std::fill(std::begin(peaks), std::end(peaks), 0.0f);
	loudEnergy = 0.0;
	loudBlocks = clippedBlocks = blocks = 0;

	/* Without the limit of the mix, to know when the sound goes over it. */
	const audio_convert_info conversion = {info.samples_per_sec, AUDIO_FORMAT_FLOAT_PLANAR, info.speakers, true};
	obs_add_raw_audio_callback(0, &conversion, AudioReceived, this);
}

void Rehearsal::AudioReceived(void *param, size_t, struct audio_data *data)
{
	auto rehearsal = static_cast<Rehearsal *>(param);
	std::scoped_lock lock(rehearsal->audioMutex);

	float blockPeak = 0.0f;
	double energy = 0.0;
	for (size_t channel = 0; channel < rehearsal->channels; channel++) {
		auto samples = reinterpret_cast<const float *>(data->data[channel]);
		float peak = 0.0f;
		double sum = 0.0;
		for (uint32_t i = 0; i < data->frames; i++) {
			peak = std::max(peak, std::abs(samples[i]));
			sum += double(samples[i]) * samples[i];
		}
		rehearsal->peaks[channel] = std::max(rehearsal->peaks[channel], peak);
		blockPeak = std::max(blockPeak, peak);
		energy = std::max(energy, data->frames ? sum / data->frames : 0.0);
	}

	rehearsal->blocks++;
	if (blockPeak >= 1.0f) {
		rehearsal->clippedBlocks++;
	}
	if (std::sqrt(energy) >= pauseLevel) {
		rehearsal->loudEnergy += energy;
		rehearsal->loudBlocks++;
	}
}

void Rehearsal::CountFromHere()
{
	const auto count = [](video_t *video) {
		return FrameCount{video_output_get_total_frames(video), video_output_get_skipped_frames(video)};
	};
	drawnStart = {obs_get_total_frames(), obs_get_lagged_frames()};
	horizontalStart = count(obs_get_video());
	verticalStart = count(obs_canvas_get_video(engine->Canvas()));
}

void Rehearsal::Measure()
{
	const obs_output_t *output = horizontal ? horizontal->output : vertical->output;
	const int frames = obs_output_get_total_frames(output);
	measurements.seconds = measurements.fps > 0.0 ? (int)(frames / measurements.fps) : 0;

	if (measurements.seconds < settleSeconds) {
		CountFromHere();
	}
	measurements.lateFrames = LostPercent(drawnStart, obs_get_total_frames(), obs_get_lagged_frames());
	const auto skipped = [](const FrameCount &start, video_t *video) {
		return LostPercent(start, video_output_get_total_frames(video), video_output_get_skipped_frames(video));
	};
	measurements.skippedFrames =
		std::max(horizontal ? skipped(horizontalStart, obs_get_video()) : 0.0,
			 vertical ? skipped(verticalStart, obs_canvas_get_video(engine->Canvas())) : 0.0);

	{
		std::scoped_lock lock(audioMutex);
		measurements.leftPeak = Decibels(peaks[0]);
		measurements.rightPeak = Decibels(peaks[channels > 1 ? 1 : 0]);
		measurements.level = loudBlocks ? Decibels(std::sqrt(loudEnergy / double(loudBlocks))) : -100.0;
		measurements.clippedPercent = blocks ? 100.0 * double(clippedBlocks) / double(blocks) : 0.0;
	}
}

void Rehearsal::Tick()
{
	Measure();
	emit Changed();
	if (measurements.seconds >= maxSeconds) {
		Stop();
	}
}

} // namespace JCStream
