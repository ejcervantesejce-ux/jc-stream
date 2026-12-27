#pragma once

#include <obs-frontend-api.h>
#include <obs.hpp>

#include <QObject>
#include <QString>

namespace JCStream {

/**
 * Scenes with a video that counts down to the start of the service. When the
 * video ends while its scene is on air, the next scene goes on by itself.
 *
 * What the person chose is in the private settings of the scene.
 */
class Countdown : public QObject {
	Q_OBJECT

public:
	struct Status {
		/** Null if the scene on air is not a countdown. */
		OBSSource scene;
		/** Null if it was deleted. */
		OBSSource next;
		bool videoMissing = false;
		/** Milliseconds, or -1 while the video is opening. */
		int64_t left = -1;
	};

private:
	OBSSignal ended;

	static void FrontendEvent(enum obs_frontend_event event, void *data);
	static void MediaEnded(void *data, calldata_t *);
	/** Listens to the video of the scene on air. */
	void Watch();
	void Finish(const QString &video);

public:
	explicit Countdown(QObject *parent = nullptr);
	~Countdown();

	static bool IsCountdown(obs_source_t *scene);
	static OBSSource Add(const QString &name, const QString &video, obs_source_t *next);
	static void Update(obs_source_t *scene, const QString &video, obs_source_t *next);
	static QString VideoPath(obs_source_t *scene);
	static OBSSource Next(obs_source_t *scene);

	static Status Current();
};

} // namespace JCStream
