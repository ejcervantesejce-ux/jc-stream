#pragma once

#include "Destinations.hpp"
#include "VerticalCanvas.hpp"

#include <QObject>
#include <QTimer>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace JCStream {

class Rehearsal;

enum class State { Idle, Connecting, Live, Reconnecting, Stopping, Error };

struct Status {
	State state = State::Idle;
	/** Already translated. Only set when state is Error. */
	QString error;
	int kbps = 0;
	int seconds = 0;
	double droppedPercent = 0.0;
	/** Seconds until a delayed stream starts, or until it ends when stopping. */
	int remaining = 0;
};

struct Quality {
	/** Encoder id, or empty to choose the best one available. */
	QString encoder;
	int horizontalKbps = 6000;
	int verticalKbps = 4000;
	int verticalWidth = 720;
	int audioKbps = 128;

	int VerticalHeight() const { return verticalWidth * 16 / 9; }
};

/**
 * Sends the program to several platforms at once. Each format, horizontal and
 * vertical, is encoded once and shared by all of its destinations. Each
 * destination has a connection of its own, so one that fails does not affect
 * the others.
 */
class MultistreamEngine : public QObject {
	Q_OBJECT

	struct Run;

	std::vector<Destination> destinations;
	Quality quality;
	Framing framing = Framing::Crop;
	double cropPosition = 0.5;

	std::map<QString, std::unique_ptr<Run>> runs;
	std::map<QString, QString> errors;

	OBSEncoderAutoRelease horizontalEncoder;
	OBSEncoderAutoRelease verticalEncoder;
	OBSEncoderAutoRelease audioEncoder;
	std::unique_ptr<VerticalCanvas> vertical;

	std::unique_ptr<Rehearsal> rehearsal;
	bool holdsHorizontal = false;
	bool holdsVertical = false;

	QTimer statsTimer;
	uint64_t nextRunId = 1;

	static void OutputStarted(void *data, calldata_t *params);
	static void OutputStopped(void *data, calldata_t *params);
	static void OutputReconnecting(void *data, calldata_t *params);
	static void OutputReconnected(void *data, calldata_t *params);

	void RunStateChanged(const QString &id, uint64_t runId, State state);
	void RunStopped(const QString &id, uint64_t runId, int code, const QString &lastError);
	Run *FindRun(const QString &id, uint64_t runId);

	bool FormatInUse(bool vertical) const;
	bool PrepareEncoders(bool vertical);
	void ReleaseIdleEncoders();
	void Fail(const QString &id, const QString &error);
	void UpdateStats();

	void Load();
	void Save() const;

public:
	explicit MultistreamEngine(QObject *parent = nullptr);
	~MultistreamEngine();

	const std::vector<Destination> &Destinations() const { return destinations; }
	const Destination *Find(const QString &id) const;
	/** Adds the destination, or replaces the one with the same id. */
	void SetDestination(Destination destination);
	void RemoveDestination(const QString &id);
	void SetEnabled(const QString &id, bool enabled);

	const Quality &GetQuality() const { return quality; }
	/** Fails while something is being streamed. */
	bool SetQuality(const Quality &quality);

	Framing GetFraming() const { return framing; }
	double CropPosition() const { return cropPosition; }
	void SetFraming(Framing framing, double position);
	/** Whether the person that the vertical picture follows is being seen right now. */
	bool SeesSubject() const { return vertical->SeesSubject(); }
	obs_canvas_t *Canvas() const { return vertical->Get(); }

	void Start(const QString &id);
	/** With a delay, what is still on its way is sent before stopping. */
	void Stop(const QString &id);
	void StopAll();
	/** Stops everything without sending what the delay still holds. */
	void CutAll();

	bool IsActive() const { return !runs.empty(); }
	/** Everything has been told to stop, but the delay still holds something. */
	bool IsFinishing() const;
	bool IsActive(const QString &id) const { return runs.count(id) != 0; }
	Status GetStatus(const QString &id) const;

	/** Seconds of delay in the profile, or 0 if it is off. */
	static int ConfiguredDelay();
	Rehearsal &GetRehearsal() const { return *rehearsal; }
	/** While rehearsing nothing can be sent to the platforms. */
	bool IsRehearsing() const;
	/** For the rehearsal: the same encoders as a broadcast. Fails while something is being streamed. */
	bool HoldEncoders(bool horizontal, bool vertical);
	void ReleaseHeldEncoders();
	obs_encoder_t *VideoEncoder(bool isVertical) const { return isVertical ? verticalEncoder : horizontalEncoder; }
	obs_encoder_t *AudioEncoder() const { return audioEncoder; }

	/** Hardware encoder if there is one, otherwise x264. */
	static const char *BestEncoder();
	static std::vector<const char *> AvailableEncoders();

signals:
	void DestinationsChanged();
	void StatusChanged();
	void FramingChanged();
};

} // namespace JCStream
