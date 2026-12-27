#include "WorshipScenes.hpp"
#include "PhoneCamera.hpp"

#include <OBSApp.hpp>
#include <multistream/VerticalTwins.hpp>

#include <qt-wrappers.hpp>

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrlQuery>

#include <algorithm>

#include "moc_WorshipScenes.cpp"

namespace JCStream {

namespace {

constexpr const char *browserId = "browser_source";
/* Only exists on Windows. */
constexpr const char *asioId = "asio_input_capture";
constexpr const char *defaultAddress = "http://localhost:4000";
constexpr int defaultPort = 4000;
constexpr int pollInterval = 3000;
constexpr int fadeDuration = 700;
constexpr int64_t nanosecondsPerMillisecond = 1000000;
/* One lost answer is normal over Wi-Fi. */
constexpr int maxMissedAnswers = 2;

/* The default of the browser source, and without the notice that JC Lyrics
 * shows over the picture when the network fails: it would go on air. */
constexpr const char *pageCss = "body { background-color: rgba(0, 0, 0, 0); margin: 0px auto; overflow: hidden; } "
				"#aviso { display: none !important; }";

/* Marks in the private settings, which are saved with the scene collection. */
constexpr const char *momentMark = "jcstream_moment";
constexpr const char *lyricsMark = "jcstream_lyrics";
constexpr const char *cameraMark = "jcstream_camera";
/** "shared" once the setup has put the console in all the scenes. */
constexpr const char *consoleMark = "jcstream_console";

#if defined(_WIN32)
constexpr const char *cameraId = "dshow_input";
constexpr const char *cameraSetting = "video_device_id";
#elif defined(__APPLE__)
constexpr const char *cameraId = "macos-avcapture";
constexpr const char *cameraSetting = "device";
#else
constexpr const char *cameraId = "v4l2_input";
constexpr const char *cameraSetting = "device_id";
#endif

/** The two outputs of JC Lyrics that are used. */
enum class Page {
	/** Only the text, in a band at the bottom and with a transparent background. */
	Band,
	/** The same as the projector: text, background, announcements... */
	Screen,
};

const char *PageMark(Page page)
{
	return page == Page::Band ? "band" : "screen";
}

const char *PageName(Page page)
{
	return page == Page::Band ? "JCStream.Worship.Source.Band" : "JCStream.Worship.Source.Screen";
}

QString PageUrl(QUrl address, Page page, bool vertical)
{
	address.setPath(page == Page::Band ? "/salida/jcstream-letra" : "/salida/jcstream-pantalla");
	QUrlQuery query;
	query.addQueryItem("camara", page == Page::Band ? "1" : "0");
	query.addQueryItem("formato", vertical ? "vertical" : "horizontal");
	/* As a monitor, it does not take over the video controls of the projector. */
	query.addQueryItem("monitor", "1");
	address.setQuery(query);
	return address.toString(QUrl::FullyEncoded);
}

const char *MomentMark(Moment moment)
{
	switch (moment) {
	case Moment::Welcome:
		return "welcome";
	case Moment::Worship:
		return "worship";
	case Moment::Sermon:
		return "sermon";
	case Moment::Verse:
		return "verse";
	}
	return "";
}

const char *MomentName(Moment moment)
{
	switch (moment) {
	case Moment::Welcome:
		return "JCStream.Worship.Welcome";
	case Moment::Worship:
		return "JCStream.Worship.Worship";
	case Moment::Sermon:
		return "JCStream.Worship.Sermon";
	case Moment::Verse:
		return "JCStream.Worship.Verse";
	}
	return "";
}

bool HasMark(obs_source_t *source, const char *name, const char *value)
{
	OBSDataAutoRelease data = obs_source_get_private_settings(source);
	return strcmp(obs_data_get_string(data, name), value) == 0;
}

void SetMark(obs_source_t *source, const char *name, const char *value)
{
	OBSDataAutoRelease data = obs_source_get_private_settings(source);
	obs_data_set_string(data, name, value);
}

std::vector<OBSSource> Inputs()
{
	std::vector<OBSSource> inputs;
	auto collect = [](void *data, obs_source_t *source) {
		if (!obs_source_removed(source)) {
			static_cast<std::vector<OBSSource> *>(data)->emplace_back(source);
		}
		return true;
	};
	obs_enum_sources(collect, &inputs);
	return inputs;
}

/** The ASIO sources, which give the channels of a mixing console connected by USB. */
std::vector<OBSSource> Consoles()
{
	std::vector<OBSSource> consoles;
	for (const OBSSource &source : Inputs()) {
		if (strcmp(obs_source_get_unversioned_id(source), asioId) == 0) {
			consoles.push_back(source);
		}
	}
	return consoles;
}

/** The microphones of the audio settings and the ASIO sources, where the mixing console is connected. */
template<typename Action> void ForEachMicrophone(Action action)
{
	/* Channels 1 and 2 are the sound of the computer. */
	for (uint32_t channel = 3; channel <= 6; channel++) {
		OBSSourceAutoRelease microphone = obs_get_output_source(channel);
		if (microphone) {
			action(microphone.Get());
		}
	}
	for (const OBSSource &console : Consoles()) {
		action(console.Get());
	}
}

OBSSource FindLyrics(Page page)
{
	for (const OBSSource &source : Inputs()) {
		if (HasMark(source, lyricsMark, PageMark(page))) {
			return source;
		}
	}
	return nullptr;
}

QString UnusedName(const QString &name)
{
	QString candidate = name;
	for (int i = 2;; i++) {
		OBSSourceAutoRelease existing = obs_get_source_by_name(QT_TO_UTF8(candidate));
		if (!existing) {
			return candidate;
		}
		candidate = QStringLiteral("%1 %2").arg(name).arg(i);
	}
}

std::vector<Camera> Devices()
{
	std::vector<Camera> devices;
	/* The camera sources can only list the devices once they exist. */
	OBSSourceAutoRelease probe = obs_source_create_private(cameraId, "JC Stream", nullptr);
	if (!probe) {
		return devices;
	}
	OBSProperties properties = obs_source_properties(probe);
	obs_property_t *list = obs_properties_get(properties, cameraSetting);
	if (!list) {
		return devices;
	}
	for (size_t i = 0; i < obs_property_list_item_count(list); i++) {
		const char *device = obs_property_list_item_string(list, i);
		if (device && *device && !obs_property_list_item_disabled(list, i)) {
			devices.push_back({QT_UTF8(obs_property_list_item_name(list, i)), QString(), QT_UTF8(device)});
		}
	}
	return devices;
}

QString DeviceOf(obs_source_t *source)
{
	if (strcmp(obs_source_get_unversioned_id(source), cameraId) != 0) {
		return QString();
	}
	OBSDataAutoRelease settings = obs_source_get_settings(source);
	return QT_UTF8(obs_data_get_string(settings, cameraSetting));
}

Camera DescribeCamera(obs_source_t *source)
{
	return {QT_UTF8(obs_source_get_name(source)), QT_UTF8(obs_source_get_uuid(source)), DeviceOf(source),
		PhoneCamera::NumberOf(source)};
}

/** The camera that the setup placed in the scene. */
OBSSceneItem FindCameraItem(obs_scene_t *scene)
{
	OBSSceneItem found;
	auto find = [](obs_scene_t *, obs_sceneitem_t *item, void *data) {
		OBSDataAutoRelease settings = obs_sceneitem_get_private_settings(item);
		if (obs_data_get_bool(settings, cameraMark)) {
			*static_cast<OBSSceneItem *>(data) = item;
			return false;
		}
		return true;
	};
	obs_scene_enum_items(scene, find, &found);
	return found;
}

/** Adds the source so that it covers the scene. */
OBSSceneItem AddFullScreen(obs_scene_t *scene, obs_source_t *source, obs_bounds_type bounds)
{
	obs_sceneitem_t *item = obs_scene_add(scene, source);
	if (!item) {
		return nullptr;
	}

	obs_video_info video = {};
	obs_get_video_info(&video);

	vec2 position;
	vec2_set(&position, 0.0f, 0.0f);
	vec2 size;
	vec2_set(&size, (float)video.base_width, (float)video.base_height);

	obs_sceneitem_set_alignment(item, OBS_ALIGN_LEFT | OBS_ALIGN_TOP);
	obs_sceneitem_set_pos(item, &position);
	obs_sceneitem_set_bounds_type(item, bounds);
	obs_sceneitem_set_bounds_alignment(item, OBS_ALIGN_CENTER);
	obs_sceneitem_set_bounds(item, &size);
	obs_sceneitem_set_bounds_crop(item, bounds == OBS_BOUNDS_SCALE_OUTER);
	return item;
}

OBSSource GetOrCreateCamera(const Camera &camera)
{
	if (!camera.sourceUuid.isEmpty()) {
		OBSSourceAutoRelease source = obs_get_source_by_uuid(QT_TO_UTF8(camera.sourceUuid));
		return source.Get();
	}

	if (camera.phone) {
		for (const OBSSource &source : Inputs()) {
			if (PhoneCamera::NumberOf(source) == camera.phone) {
				return source;
			}
		}
		return PhoneCamera::Create(camera.phone, UnusedName(camera.name));
	}

	/* Many cameras can only be opened once, so the scenes share the source. */
	for (const OBSSource &source : Inputs()) {
		if (DeviceOf(source) == camera.device) {
			return source;
		}
	}

	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, cameraSetting, QT_TO_UTF8(camera.device));
	OBSSourceAutoRelease source =
		obs_source_create(cameraId, QT_TO_UTF8(UnusedName(camera.name)), settings, nullptr);
	return source.Get();
}

OBSSource GetOrCreateLyrics(const QUrl &address, Page page)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "url", QT_TO_UTF8(PageUrl(address, page, false)));
	obs_data_set_string(settings, "css", pageCss);

	if (OBSSource existing = FindLyrics(page)) {
		obs_source_update(existing, settings);
		return existing;
	}

	obs_data_set_int(settings, "width", 1920);
	obs_data_set_int(settings, "height", 1080);
	/* Without this, the sound of the videos would come out of the speakers of this computer. */
	obs_data_set_bool(settings, "reroute_audio", true);

	OBSSourceAutoRelease source =
		obs_source_create(browserId, QT_TO_UTF8(UnusedName(QTStr(PageName(page)))), settings, nullptr);
	if (source) {
		SetMark(source, lyricsMark, PageMark(page));
		/* The sound of the projector already arrives through the mixing console. */
		obs_source_set_muted(source, true);
	}
	return source.Get();
}

bool Contains(obs_scene_t *scene, obs_source_t *source)
{
	struct Search {
		obs_source_t *source;
		bool found;
	} search = {source, false};
	auto find = [](obs_scene_t *, obs_sceneitem_t *item, void *data) {
		auto search = static_cast<Search *>(data);
		search->found = obs_sceneitem_get_source(item) == search->source;
		return !search->found;
	};
	obs_scene_enum_items(scene, find, &search);
	return search.found;
}

void SetFade(obs_source_t *scene)
{
	OBSDataAutoRelease data = obs_source_get_private_settings(scene);
	obs_data_set_string(data, "transition", obs_source_get_display_name("fade_transition"));
	obs_data_set_int(data, "transition_duration", fadeDuration);
}

bool IsEmpty(obs_source_t *source)
{
	bool empty = true;
	auto stop = [](obs_scene_t *, obs_sceneitem_t *, void *data) {
		*static_cast<bool *>(data) = false;
		return false;
	};
	obs_scene_enum_items(obs_scene_from_source(source), stop, &empty);
	return empty;
}

} // namespace

WorshipScenes::WorshipScenes(QObject *parent) : QObject(parent)
{
	obs_frontend_add_event_callback(FrontendEvent, this);

	pollTimer.setInterval(pollInterval);
	connect(&pollTimer, &QTimer::timeout, this, &WorshipScenes::Poll);
	pollTimer.start();

	ResetTwins();
	Poll();
}

WorshipScenes::~WorshipScenes()
{
	obs_frontend_remove_event_callback(FrontendEvent, this);
	VerticalTwins::Clear(this);
}

void WorshipScenes::FrontendEvent(enum obs_frontend_event event, void *data)
{
	auto worship = static_cast<WorshipScenes *>(data);

	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		emit worship->CurrentChanged();
		break;
	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
		emit worship->ScenesChanged();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
	case OBS_FRONTEND_EVENT_EXIT:
		VerticalTwins::Clear(worship);
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		worship->ResetTwins();
		worship->ForgetLyricsState();
		emit worship->ScenesChanged();
		worship->Poll();
		break;
	default:
		break;
	}
}

bool WorshipScenes::Supported()
{
	return obs_source_get_display_name(browserId) != nullptr;
}

bool WorshipScenes::SupportsConsole()
{
	return obs_source_get_display_name(asioId) != nullptr;
}

QUrl WorshipScenes::ParseAddress(const QString &text)
{
	QString address = text.trimmed();
	if (!address.contains("://")) {
		address.prepend("http://");
	}

	const QUrl url(address, QUrl::StrictMode);
	if (!url.isValid() || url.host().isEmpty() || (url.scheme() != "http" && url.scheme() != "https")) {
		return QUrl();
	}

	QUrl result;
	result.setScheme(url.scheme());
	result.setHost(url.host());
	result.setPort(url.port(url.scheme() == "http" ? defaultPort : -1));
	return result;
}

bool WorshipScenes::IsMoment(obs_source_t *scene)
{
	return !HasMark(scene, momentMark, "");
}

bool WorshipScenes::IsVerse(obs_source_t *scene)
{
	return HasMark(scene, momentMark, MomentMark(Moment::Verse));
}

OBSSource WorshipScenes::Find(Moment moment) const
{
	OBSSource found;
	obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);
	for (size_t i = 0; i < scenes.sources.num; i++) {
		if (HasMark(scenes.sources.array[i], momentMark, MomentMark(moment))) {
			found = scenes.sources.array[i];
			break;
		}
	}
	obs_frontend_source_list_free(&scenes);
	return found;
}

bool WorshipScenes::Exists() const
{
	return std::any_of(allMoments.begin(), allMoments.end(), [this](Moment moment) { return Find(moment); });
}

std::optional<Moment> WorshipScenes::Current() const
{
	OBSSourceAutoRelease current = obs_frontend_get_current_scene();
	if (current) {
		for (Moment moment : allMoments) {
			if (HasMark(current, momentMark, MomentMark(moment))) {
				return moment;
			}
		}
	}
	return std::nullopt;
}

void WorshipScenes::Show(Moment moment)
{
	if (OBSSource scene = Find(moment)) {
		obs_frontend_set_current_scene(scene);
	}
}

std::vector<Camera> WorshipScenes::AvailableCameras() const
{
	std::vector<Camera> cameras;
	for (const OBSSource &source : Inputs()) {
		const uint32_t flags = obs_source_get_output_flags(source);
		/* Asynchronous video covers cameras, capture cards and network video. */
		if ((flags & OBS_SOURCE_ASYNC_VIDEO) == OBS_SOURCE_ASYNC_VIDEO) {
			cameras.push_back(DescribeCamera(source));
		}
	}

	for (Camera &device : Devices()) {
		const bool used = std::any_of(cameras.begin(), cameras.end(), [&device](const Camera &camera) {
			return camera.device == device.device;
		});
		if (!used) {
			cameras.push_back(std::move(device));
		}
	}

	const std::vector<int> phones = PhoneCamera::InUse();
	for (int phone = 1; phone <= PhoneCamera::maxPhones; phone++) {
		if (std::find(phones.begin(), phones.end(), phone) == phones.end()) {
			cameras.push_back({PhoneCamera::Name(phone), QString(), QString(), phone});
		}
	}
	return cameras;
}

WorshipScenes::Cameras WorshipScenes::SelectedCameras() const
{
	Cameras cameras;
	for (Moment moment : allMoments) {
		OBSSource scene = Find(moment);
		if (!scene || !HasCamera(moment)) {
			continue;
		}
		OBSSceneItem item = FindCameraItem(obs_scene_from_source(scene));
		cameras[moment] = item ? std::optional(DescribeCamera(obs_sceneitem_get_source(item))) : std::nullopt;
	}
	return cameras;
}

OBSSource WorshipScenes::AddCameraScene(const QString &name, const Camera &camera)
{
	OBSSource source = GetOrCreateCamera(camera);
	if (!source) {
		return nullptr;
	}
	/* The camera usually has the same name, and OBS does not allow repeating it. */
	OBSSourceAutoRelease existing = obs_get_source_by_name(QT_TO_UTF8(name));
	const QString sceneName = existing ? QTStr("JCStream.Buttons.SceneName").arg(name) : name;
	OBSSceneAutoRelease scene = obs_scene_create(QT_TO_UTF8(UnusedName(sceneName)));
	OBSSource sceneSource = obs_scene_get_source(scene);
	SetFade(sceneSource);
	AddFullScreen(scene, source, OBS_BOUNDS_SCALE_OUTER);
	AddConsoles(scene);
	return sceneSource;
}

void WorshipScenes::AddConsoles(obs_scene_t *scene)
{
	for (const OBSSource &console : Consoles()) {
		if (!Contains(scene, console)) {
			obs_scene_add(scene, console);
		}
	}
}

QUrl WorshipScenes::Address() const
{
	for (Page page : {Page::Band, Page::Screen}) {
		if (OBSSource source = FindLyrics(page)) {
			OBSDataAutoRelease settings = obs_source_get_settings(source);
			const QUrl address = ParseAddress(QT_UTF8(obs_data_get_string(settings, "url")));
			if (address.isValid()) {
				return address;
			}
		}
	}
	return QUrl(defaultAddress);
}

void WorshipScenes::SetUp(const QUrl &address, const Cameras &cameras, const std::vector<OBSSource> &otherScenes)
{
	const bool addressChanged = address != Address();

	OBSSourceAutoRelease current = obs_frontend_get_current_scene();
	const std::vector<OBSSource> consoles = Consoles();
	const bool startWithWelcome = current && IsEmpty(current) && !Current();

	/* Each new scene goes to the list right below the current one, so the last one goes first. */
	for (auto it = allMoments.rbegin(); it != allMoments.rend(); ++it) {
		const Moment moment = *it;
		OBSSource sceneSource = Find(moment);
		const bool isNew = !sceneSource;
		if (isNew) {
			OBSSceneAutoRelease created =
				obs_scene_create(QT_TO_UTF8(UnusedName(QTStr(MomentName(moment)))));
			sceneSource = obs_scene_get_source(created);
			SetMark(sceneSource, momentMark, MomentMark(moment));

			SetFade(sceneSource);
		}
		obs_scene_t *scene = obs_scene_from_source(sceneSource);

		const auto selected = cameras.find(moment);
		if (HasCamera(moment) && selected != cameras.end()) {
			OBSSource camera = selected->second ? GetOrCreateCamera(*selected->second) : OBSSource();
			OBSSceneItem item = FindCameraItem(scene);
			if (!item || obs_sceneitem_get_source(item) != camera) {
				if (item) {
					obs_sceneitem_remove(item);
				}
				if (camera && (item = AddFullScreen(scene, camera, OBS_BOUNDS_SCALE_OUTER))) {
					OBSDataAutoRelease data = obs_sceneitem_get_private_settings(item);
					obs_data_set_bool(data, cameraMark, true);
					obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
				}
			}
		}

		if (moment == Moment::Worship || moment == Moment::Verse) {
			const Page page = moment == Moment::Worship ? Page::Band : Page::Screen;
			const bool missing = !FindLyrics(page);
			OBSSource lyrics = GetOrCreateLyrics(address, page);
			/* If someone took the lyrics out of the scene, they stay out. */
			if (lyrics && (isNew || missing) && !Contains(scene, lyrics)) {
				AddFullScreen(scene, lyrics, OBS_BOUNDS_SCALE_INNER);
			}
		}

		/* The sound of the console must not stop when the scene changes. If someone took it
		 * out of a scene later, it stays out. */
		for (const OBSSource &console : consoles) {
			if ((isNew || !HasMark(console, consoleMark, "shared")) && !Contains(scene, console)) {
				obs_scene_add(scene, console);
			}
		}
	}
	for (const OBSSource &console : consoles) {
		if (!HasMark(console, consoleMark, "shared")) {
			for (const OBSSource &other : otherScenes) {
				obs_scene_t *scene = obs_scene_from_source(other);
				if (scene && !Contains(scene, console)) {
					obs_scene_add(scene, console);
				}
			}
		}
		SetMark(console, consoleMark, "shared");
	}

	ResetTwins();
	if (addressChanged) {
		ForgetLyricsState();
	}

	/* Never while there is something to see on air. */
	if (startWithWelcome) {
		Show(Moment::Welcome);
	}
	obs_frontend_save();

	emit ScenesChanged();
	Poll();
}

bool WorshipScenes::HasMicrophone()
{
	bool found = false;
	ForEachMicrophone([&found](obs_source_t *) { found = true; });
	return found;
}

int WorshipScenes::SoundDelay()
{
	int delay = 0;
	ForEachMicrophone([&delay](obs_source_t *microphone) {
		delay = std::max(delay, (int)(obs_source_get_sync_offset(microphone) / nanosecondsPerMillisecond));
	});
	return delay;
}

void WorshipScenes::SetSoundDelay(int milliseconds)
{
	/* Someone may have given each microphone its own delay in the mixer. */
	if (milliseconds == SoundDelay()) {
		return;
	}
	ForEachMicrophone([milliseconds](obs_source_t *microphone) {
		obs_source_set_sync_offset(microphone, milliseconds * nanosecondsPerMillisecond);
	});
	obs_frontend_save();
}

void WorshipScenes::ResetTwins()
{
	const QUrl address = Address();

	std::vector<VerticalTwins::Twin> twins;
	for (Page page : {Page::Band, Page::Screen}) {
		OBSSource horizontal = FindLyrics(page);
		if (!horizontal) {
			continue;
		}

		OBSDataAutoRelease settings = obs_data_create();
		obs_data_set_string(settings, "url", QT_TO_UTF8(PageUrl(address, page, true)));
		obs_data_set_string(settings, "css", pageCss);
		obs_data_set_int(settings, "width", 1080);
		obs_data_set_int(settings, "height", 1920);
		obs_data_set_bool(settings, "reroute_audio", true);

		OBSSourceAutoRelease vertical = obs_source_create_private(browserId, "JC Lyrics 9:16", settings);
		if (!vertical) {
			continue;
		}
		/* The horizontal one already has the sound. */
		obs_source_set_muted(vertical, true);
		twins.push_back({horizontal, vertical.Get()});
	}
	VerticalTwins::Set(this, twins);
}

void WorshipScenes::ForgetLyricsState()
{
	missedAnswers = 0;
	lyricsState = LyricsState::Unknown;
	emit LyricsStateChanged();
}

bool WorshipScenes::IsLyricsAnswer(QNetworkReply *reply)
{
	if (reply->error() != QNetworkReply::NoError) {
		return false;
	}
	const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
	return answer["ok"].toBool() && answer["version"].isString();
}

void WorshipScenes::Poll()
{
	if (polling || !Exists()) {
		return;
	}
	polling = true;

	const QUrl address = Address();
	QUrl url = address;
	url.setPath("/api/ping");
	QNetworkRequest request(url);
	request.setTransferTimeout(pollInterval);

	QNetworkReply *reply = network.get(request);
	connect(reply, &QNetworkReply::finished, this, [this, reply, address]() {
		reply->deleteLater();
		polling = false;
		if (address != Address()) {
			Poll();
			return;
		}
		PollFinished(IsLyricsAnswer(reply));
	});
}

void WorshipScenes::PollFinished(bool online)
{
	missedAnswers = online ? 0 : missedAnswers + 1;
	if (!online && lyricsState == LyricsState::Online && missedAnswers < maxMissedAnswers) {
		return;
	}

	/* The pages may have failed to load. And if the network was cut, they can
	 * take minutes to notice and would keep showing the old lyrics. */
	if (online && lyricsState == LyricsState::Offline) {
		ReloadPages();
	}

	const LyricsState state = online ? LyricsState::Online : LyricsState::Offline;
	if (lyricsState != state) {
		lyricsState = state;
		emit LyricsStateChanged();
	}
}

void WorshipScenes::ReloadPages()
{
	for (Page page : {Page::Band, Page::Screen}) {
		OBSSource source = FindLyrics(page);
		if (!source) {
			continue;
		}
		OBSProperties properties = obs_source_properties(source);
		if (obs_property_t *refresh = obs_properties_get(properties, "refreshnocache")) {
			obs_property_button_clicked(refresh, source);
		}
	}
	/* The vertical pages are created again, which also loads them. */
	ResetTwins();
}

} // namespace JCStream
