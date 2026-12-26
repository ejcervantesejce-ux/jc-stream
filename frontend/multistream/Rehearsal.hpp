#pragma once

#include "RehearsalReport.hpp"
#include "SpeedTest.hpp"

#include <obs.hpp>

#include <QObject>
#include <QTimer>

#include <atomic>
#include <memory>
#include <mutex>

namespace JCStream {

class MultistreamEngine;

/**
 * Encodes exactly what a broadcast would send, but into files on this computer:
 * nothing goes to any platform. Meanwhile it measures the sound, the frames that
 * are lost and the upload speed. Only the last rehearsal is kept.
 */
class Rehearsal : public QObject {
	Q_OBJECT

	struct Recording {
		Rehearsal *rehearsal;
		uint64_t runId;
		/** Set from the threads of the output. */
		std::atomic<bool> ended = false;
		OBSOutputAutoRelease output;
		/* After the output, so that it is disconnected before the output is released. */
		OBSSignal stopped;
	};

	struct FrameCount {
		uint32_t total = 0;
		uint32_t lost = 0;
	};

	MultistreamEngine *engine;
	std::unique_ptr<Recording> horizontal;
	std::unique_ptr<Recording> vertical;
	uint64_t runId = 0;
	int pending = 0;
	bool running = false;
	bool stopping = false;

	QString horizontalPath;
	QString verticalPath;

	Measurements measurements;
	QTimer timer;
	SpeedTest speedTest;

	FrameCount drawnStart;
	FrameCount horizontalStart;
	FrameCount verticalStart;

	/* Written by the audio thread. */
	std::mutex audioMutex;
	bool listening = false;
	size_t channels = 0;
	float peaks[2] = {};
	double loudEnergy = 0.0;
	uint64_t loudBlocks = 0;
	uint64_t clippedBlocks = 0;
	uint64_t blocks = 0;

	static void RecordingStopped(void *data, calldata_t *params);
	static void AudioReceived(void *param, size_t mix, struct audio_data *data);

	std::unique_ptr<Recording> Record(bool isVertical, const QString &path);
	void RecordingFinished(uint64_t id, int code, const QString &lastError);
	void Listen(bool listen);
	void CountFromHere();
	void Measure();
	void Tick();
	void Finish();
	void Discard();

public:
	explicit Rehearsal(MultistreamEngine *engine);
	~Rehearsal();

	/** Long enough to try a whole song, without filling the disk. */
	static constexpr int maxSeconds = 15 * 60;

	/** @return empty if it started, or the reason, already translated. */
	QString Start();
	void Stop();

	bool IsRunning() const { return running; }
	bool IsStopping() const { return stopping; }
	int Seconds() const { return measurements.seconds; }

	const Measurements &Result() const { return measurements; }
	/** Empty if that format was not rehearsed. */
	const QString &VideoPath(bool isVertical) const { return isVertical ? verticalPath : horizontalPath; }

signals:
	void Changed();
	void Finished();
};

} // namespace JCStream
