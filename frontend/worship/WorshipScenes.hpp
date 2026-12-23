#pragma once

#include <obs-frontend-api.h>
#include <obs.hpp>

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>

#include <array>
#include <map>
#include <optional>
#include <vector>

namespace JCStream {

/** Moments of a church service. Each one has a scene. */
enum class Moment { Welcome, Worship, Sermon, Verse };

constexpr std::array allMoments = {Moment::Welcome, Moment::Worship, Moment::Sermon, Moment::Verse};
/** The verse only shows JC Lyrics. */
constexpr bool HasCamera(Moment moment)
{
	return moment != Moment::Verse;
}

struct Camera {
	QString name;
	/** Source that already exists. Empty if it has to be created for the device. */
	QString sourceUuid;
	QString device;

	bool operator==(const Camera &other) const { return sourceUuid == other.sourceUuid && device == other.device; }
};

/**
 * Creates and finds the scenes of the service in the current scene collection,
 * and connects them to JC Lyrics, which publishes its output as web pages.
 *
 * The scenes and sources are recognized by a mark in their private settings,
 * so they can be renamed and edited like any other.
 */
class WorshipScenes : public QObject {
	Q_OBJECT

public:
	enum class LyricsState { Unknown, Offline, Online };

	using Cameras = std::map<Moment, std::optional<Camera>>;

private:
	QNetworkAccessManager network;
	QTimer pollTimer;
	LyricsState lyricsState = LyricsState::Unknown;
	/** The pages may have been opened while JC Lyrics was closed, so they would have to be loaded again. */
	bool pagesFailed = true;
	bool polling = false;

	static void FrontendEvent(enum obs_frontend_event event, void *data);

	void Poll();
	void PollFinished(bool online);
	void ReloadPages();
	/** Updates the vertical version of the lyrics after the sources change. */
	void ResetTwins();

public:
	explicit WorshipScenes(QObject *parent = nullptr);
	~WorshipScenes();

	/** Whether this build can show web pages, which the lyrics need. */
	static bool Supported();
	/** Address without a path, or an invalid one if the text is not an address. */
	static QUrl ParseAddress(const QString &text);

	OBSSource Find(Moment moment) const;
	bool Exists() const;
	std::optional<Moment> Current() const;
	/** Changes what is on air, with the transition of the scene. */
	void Show(Moment moment);

	/** Devices that are connected, and the cameras that are already in the scenes. */
	std::vector<Camera> AvailableCameras() const;
	Cameras SelectedCameras() const;
	QUrl Address() const;
	/** Creates what is missing. Keeps the changes made to the scenes that exist. */
	void SetUp(const QUrl &address, const Cameras &cameras);

	LyricsState GetLyricsState() const { return lyricsState; }

signals:
	void ScenesChanged();
	void CurrentChanged();
	void LyricsStateChanged();
};

} // namespace JCStream
