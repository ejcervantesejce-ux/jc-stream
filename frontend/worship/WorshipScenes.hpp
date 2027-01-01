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

class QNetworkReply;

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
	/** Number of the phone, or 0 if it is not one. */
	int phone = 0;

	bool operator==(const Camera &other) const
	{
		return sourceUuid == other.sourceUuid && device == other.device && phone == other.phone;
	}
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
	/** In a row. */
	int missedAnswers = 0;
	bool polling = false;

	static void FrontendEvent(enum obs_frontend_event event, void *data);

	void Poll();
	void PollFinished(bool online);
	void ForgetLyricsState();
	void ReloadPages();
	/** Updates the vertical version of the lyrics after the sources change. */
	void ResetTwins();

public:
	explicit WorshipScenes(QObject *parent = nullptr);
	~WorshipScenes();

	/** Whether this build can show web pages, which the lyrics need. */
	static bool Supported();
	/** Whether this build can receive a mixing console through ASIO. */
	static bool SupportsConsole();
	/** Address without a path, or an invalid one if the text is not an address. */
	static QUrl ParseAddress(const QString &text);
	/** Whether the answer to "/api/ping" comes from JC Lyrics. */
	static bool IsLyricsAnswer(QNetworkReply *reply);

	static bool IsMoment(obs_source_t *scene);
	static bool IsVerse(obs_source_t *scene);
	OBSSource Find(Moment moment) const;
	bool Exists() const;
	std::optional<Moment> Current() const;
	/** Changes what is on air, with the transition of the scene. */
	void Show(Moment moment);

	/** Devices that are connected, and the cameras that are already in the scenes. */
	std::vector<Camera> AvailableCameras() const;
	Cameras SelectedCameras() const;
	/** Creates a scene with only the camera. Null if it could not be created. */
	static OBSSource AddCameraScene(const QString &name, const Camera &camera);
	/** Adds the mixing console, so that its sound does not stop when the scene is shown. */
	static void AddConsoles(obs_scene_t *scene);
	QUrl Address() const;
	/**
	 * Creates what is missing. Keeps the changes made to the scenes that exist.
	 *
	 * @param otherScenes the ones with a button of their own, which also need the sound of the console
	 */
	void SetUp(const QUrl &address, const Cameras &cameras, const std::vector<OBSSource> &otherScenes);

	/** Milliseconds that the microphones wait for the image of the cameras. */
	static bool HasMicrophone();
	static int SoundDelay();
	static void SetSoundDelay(int milliseconds);

	LyricsState GetLyricsState() const { return lyricsState; }

signals:
	void ScenesChanged();
	void CurrentChanged();
	void LyricsStateChanged();
};

} // namespace JCStream
