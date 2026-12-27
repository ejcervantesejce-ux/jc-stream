#include "Countdown.hpp"

#include <multistream/VerticalCanvas.hpp>

#include <qt-wrappers.hpp>

#include <QFileInfo>

#include <algorithm>

#include "moc_Countdown.cpp"

namespace JCStream {

namespace {

constexpr const char *videoId = "ffmpeg_source";
constexpr const char *nextMark = "jcstream_countdown_next";
constexpr const char *videoMark = "jcstream_countdown_video";
constexpr const char *pathSetting = "local_file";
constexpr int fadeDuration = 700;

OBSSource FindVideo(obs_source_t *scene)
{
	OBSSource found;
	auto find = [](obs_scene_t *, obs_sceneitem_t *item, void *data) {
		obs_source_t *source = obs_sceneitem_get_source(item);
		OBSDataAutoRelease settings = obs_source_get_private_settings(source);
		if (!obs_data_get_bool(settings, videoMark)) {
			return true;
		}
		*static_cast<OBSSource *>(data) = source;
		return false;
	};
	obs_scene_enum_items(obs_scene_from_source(scene), find, &found);
	return found;
}

QString UnusedName(const QString &name)
{
	QString candidate = name;
	for (int i = 2; OBSSourceAutoRelease(obs_get_source_by_name(QT_TO_UTF8(candidate))); i++) {
		candidate = QStringLiteral("%1 %2").arg(name).arg(i);
	}
	return candidate;
}

void SetNext(obs_source_t *scene, obs_source_t *next)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(scene);
	obs_data_set_string(settings, nextMark, next ? obs_source_get_uuid(next) : "");
}

} // namespace

Countdown::Countdown(QObject *parent) : QObject(parent)
{
	obs_frontend_add_event_callback(FrontendEvent, this);
	Watch();
}

Countdown::~Countdown()
{
	obs_frontend_remove_event_callback(FrontendEvent, this);
}

void Countdown::FrontendEvent(enum obs_frontend_event event, void *data)
{
	auto countdown = static_cast<Countdown *>(data);

	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		countdown->Watch();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
	case OBS_FRONTEND_EVENT_EXIT:
		countdown->ended.Disconnect();
		break;
	default:
		break;
	}
}

void Countdown::Watch()
{
	ended.Disconnect();
	OBSSourceAutoRelease scene = obs_frontend_get_current_scene();
	OBSSource video = scene ? FindVideo(scene) : OBSSource();
	if (video) {
		ended.Connect(obs_source_get_signal_handler(video), "media_ended", MediaEnded, this);
	}
}

void Countdown::MediaEnded(void *data, calldata_t *params)
{
	auto countdown = static_cast<Countdown *>(data);
	auto source = static_cast<obs_source_t *>(calldata_ptr(params, "source"));
	const QString video = QT_UTF8(obs_source_get_uuid(source));
	/* It comes from the thread that plays the video. */
	QMetaObject::invokeMethod(countdown, [countdown, video]() { countdown->Finish(video); }, Qt::QueuedConnection);
}

void Countdown::Finish(const QString &uuid)
{
	/* The person may have changed the scene at the last moment. */
	OBSSourceAutoRelease scene = obs_frontend_get_current_scene();
	OBSSource video = scene ? FindVideo(scene) : OBSSource();
	if (!video || uuid != QT_UTF8(obs_source_get_uuid(video)) ||
	    obs_source_media_get_state(video) != OBS_MEDIA_STATE_ENDED) {
		return;
	}
	if (OBSSource next = Next(scene)) {
		blog(LOG_INFO, "[countdown] The video ended, switching to '%s'", obs_source_get_name(next));
		obs_frontend_set_current_scene(next);
	}
}

bool Countdown::IsCountdown(obs_source_t *scene)
{
	return FindVideo(scene) != nullptr;
}

OBSSource Countdown::Add(const QString &name, const QString &path, obs_source_t *next)
{
	OBSDataAutoRelease settings = obs_data_create();
	/* The last picture stays while the next scene appears. */
	obs_data_set_bool(settings, "clear_on_media_end", false);
	obs_data_set_bool(settings, "restart_on_activate", true);
	obs_data_set_bool(settings, "looping", false);
	obs_data_set_string(settings, pathSetting, QT_TO_UTF8(path));

	const QString sceneName = UnusedName(name);
	OBSSourceAutoRelease video = obs_source_create(
		videoId, QT_TO_UTF8(UnusedName(QStringLiteral("%1 (video)").arg(sceneName))), settings, nullptr);
	if (!video) {
		return nullptr;
	}
	OBSDataAutoRelease videoData = obs_source_get_private_settings(video);
	obs_data_set_bool(videoData, videoMark, true);

	OBSSceneAutoRelease scene = obs_scene_create(QT_TO_UTF8(sceneName));
	OBSSource sceneSource = obs_scene_get_source(scene);
	OBSDataAutoRelease data = obs_source_get_private_settings(sceneSource);
	obs_data_set_string(data, "transition", obs_source_get_display_name("fade_transition"));
	obs_data_set_int(data, "transition_duration", fadeDuration);
	/* The numbers go from side to side, and a crop would cut them. */
	obs_data_set_bool(data, VerticalCanvas::wholeMark, true);
	SetNext(sceneSource, next);

	/* Without the mixing console, because the video has its own sound. */
	if (obs_sceneitem_t *item = obs_scene_add(scene, video)) {
		obs_video_info info = {};
		obs_get_video_info(&info);
		vec2 size;
		vec2_set(&size, (float)info.base_width, (float)info.base_height);
		obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_SCALE_INNER);
		obs_sceneitem_set_bounds(item, &size);
		obs_sceneitem_set_locked(item, true);
	}
	return sceneSource;
}

void Countdown::Update(obs_source_t *scene, const QString &path, obs_source_t *next)
{
	SetNext(scene, next);
	OBSSource video = FindVideo(scene);
	/* The same video must not start again if it is on air. */
	if (video && path != VideoPath(scene)) {
		OBSDataAutoRelease settings = obs_data_create();
		obs_data_set_string(settings, pathSetting, QT_TO_UTF8(path));
		obs_source_update(video, settings);
	}
	obs_frontend_save();
}

QString Countdown::VideoPath(obs_source_t *scene)
{
	OBSSource video = FindVideo(scene);
	if (!video) {
		return QString();
	}
	OBSDataAutoRelease settings = obs_source_get_settings(video);
	return QT_UTF8(obs_data_get_string(settings, pathSetting));
}

OBSSource Countdown::Next(obs_source_t *scene)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(scene);
	OBSSourceAutoRelease next = obs_get_source_by_uuid(obs_data_get_string(settings, nextMark));
	return next && !obs_source_removed(next) ? OBSSource(next.Get()) : OBSSource();
}

Countdown::Status Countdown::Current()
{
	Status status;
	OBSSourceAutoRelease scene = obs_frontend_get_current_scene();
	OBSSource video = scene ? FindVideo(scene) : OBSSource();
	if (!video) {
		return status;
	}
	status.scene = scene.Get();
	status.next = Next(scene);
	status.videoMissing = !QFileInfo::exists(VideoPath(scene));
	const int64_t duration = obs_source_media_get_duration(video);
	if (duration > 0) {
		status.left = std::max<int64_t>(duration - obs_source_media_get_time(video), 0);
	}
	return status;
}

} // namespace JCStream
