#include "LowerThirds.hpp"

#include <OBSApp.hpp>
#include <multistream/VerticalTwins.hpp>

#include <qt-wrappers.hpp>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

#include <algorithm>

#include "moc_LowerThirds.cpp"

namespace JCStream {

namespace {

constexpr const char *browserId = "browser_source";
constexpr const char *configFile = "jc-stream/lower-thirds.json";
constexpr const char *sourceMark = "jcstream_lower_third";
constexpr const char *emptyPage = "data:text/html,";
/** A little longer than the animation of lower-third.html. */
constexpr int leaveDuration = 500;

QString ConfigPath()
{
	BPtr<char> path = GetAppConfigPathPtr(configFile);
	return QT_UTF8(path);
}

/** The whole page goes in the address, so it does not depend on files of this computer. */
QString PageUrl(const LowerThird &lowerThird)
{
	QFile file(":/worship/lower-third.html");
	if (!file.open(QIODevice::ReadOnly)) {
		return emptyPage;
	}

	QByteArray data = QJsonDocument(QJsonObject{
						{"name", lowerThird.name},
						{"detail", lowerThird.detail},
						{"style", lowerThird.style},
						{"color", lowerThird.color},
						{"top", lowerThird.top},
						{"seconds", lowerThird.seconds},
					})
				  .toJson(QJsonDocument::Compact);
	/* The text cannot close the script. */
	data.replace("<", "\\u003c");

	QByteArray page = file.readAll();
	page.replace("const data = null;", "const data = " + data + ";");
	return "data:text/html;charset=utf-8;base64," + QString::fromLatin1(page.toBase64());
}

OBSSource FindSource()
{
	OBSSource found;
	auto find = [](void *data, obs_source_t *source) {
		OBSDataAutoRelease settings = obs_source_get_private_settings(source);
		if (!obs_source_removed(source) && obs_data_get_bool(settings, sourceMark)) {
			*static_cast<OBSSource *>(data) = source;
			return false;
		}
		return true;
	};
	obs_enum_sources(find, &found);
	return found;
}

OBSDataAutoRelease PageSettings(uint32_t width, uint32_t height)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "url", emptyPage);
	obs_data_set_string(settings, "css", "");
	obs_data_set_int(settings, "width", width);
	obs_data_set_int(settings, "height", height);
	return settings;
}

OBSSource CreateSource()
{
	QString name = QTStr("JCStream.LowerThirds.Source");
	for (int i = 2; OBSSourceAutoRelease(obs_get_source_by_name(QT_TO_UTF8(name))); i++) {
		name = QStringLiteral("%1 %2").arg(QTStr("JCStream.LowerThirds.Source")).arg(i);
	}

	OBSDataAutoRelease settings = PageSettings(1920, 1080);
	OBSSourceAutoRelease source = obs_source_create(browserId, QT_TO_UTF8(name), settings, nullptr);
	if (source) {
		OBSDataAutoRelease data = obs_source_get_private_settings(source);
		obs_data_set_bool(data, sourceMark, true);
	}
	return source.Get();
}

/** Leaves the source visible in the scene. Keeps the place that someone gave it. */
void PlaceInScene(obs_scene_t *scene, obs_source_t *source)
{
	struct Search {
		obs_source_t *source;
		OBSSceneItem item;
	} search = {source, nullptr};
	auto find = [](obs_scene_t *, obs_sceneitem_t *item, void *data) {
		auto search = static_cast<Search *>(data);
		if (obs_sceneitem_get_source(item) != search->source) {
			return true;
		}
		search->item = item;
		return false;
	};
	obs_scene_enum_items(scene, find, &search);

	if (search.item) {
		obs_sceneitem_set_visible(search.item, true);
		return;
	}

	obs_sceneitem_t *item = obs_scene_add(scene, source);
	if (!item) {
		return;
	}
	obs_video_info video = {};
	obs_get_video_info(&video);
	vec2 size;
	vec2_set(&size, (float)video.base_width, (float)video.base_height);
	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_SCALE_INNER);
	obs_sceneitem_set_bounds(item, &size);
	obs_sceneitem_set_order(item, OBS_ORDER_MOVE_TOP);
	/* It covers the whole picture, so it would get in the way when clicking on the preview. */
	obs_sceneitem_set_locked(item, true);
}

void SendLeave(obs_source_t *source)
{
	if (!source) {
		return;
	}
	calldata_t data = {};
	calldata_set_string(&data, "eventName", "jcstreamLeave");
	calldata_set_string(&data, "jsonString", "null");
	proc_handler_call(obs_source_get_proc_handler(source), "javascript_event", &data);
	calldata_free(&data);
}

} // namespace

LowerThirds::LowerThirds(QObject *parent) : QObject(parent)
{
	Load();

	offTimer.setSingleShot(true);
	connect(&offTimer, &QTimer::timeout, this, &LowerThirds::Hide);
	leaveTimer.setSingleShot(true);
	connect(&leaveTimer, &QTimer::timeout, this, &LowerThirds::Left);

	obs_frontend_add_event_callback(FrontendEvent, this);
	Reset();
}

LowerThirds::~LowerThirds()
{
	obs_frontend_remove_event_callback(FrontendEvent, this);
	VerticalTwins::Clear(this);
}

void LowerThirds::FrontendEvent(enum obs_frontend_event event, void *data)
{
	auto lowerThirds = static_cast<LowerThirds *>(data);

	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		/* The name belongs to the person of the scene that left. */
		lowerThirds->Hide();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
	case OBS_FRONTEND_EVENT_EXIT:
		VerticalTwins::Clear(lowerThirds);
		lowerThirds->vertical = nullptr;
		break;
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		lowerThirds->Reset();
		break;
	default:
		break;
	}
}

bool LowerThirds::Supported()
{
	return obs_source_get_display_name(browserId) != nullptr;
}

void LowerThirds::Load()
{
	OBSDataAutoRelease data = obs_data_create_from_json_file_safe(QT_TO_UTF8(ConfigPath()), "bak");
	if (!data) {
		return;
	}
	OBSDataArrayAutoRelease saved = obs_data_get_array(data, "lowerThirds");
	for (size_t i = 0; i < obs_data_array_count(saved); i++) {
		OBSDataAutoRelease item = obs_data_array_item(saved, i);
		LowerThird lowerThird;
		lowerThird.id = QT_UTF8(obs_data_get_string(item, "id"));
		lowerThird.name = QT_UTF8(obs_data_get_string(item, "name"));
		lowerThird.detail = QT_UTF8(obs_data_get_string(item, "detail"));
		lowerThird.style = QT_UTF8(obs_data_get_string(item, "style"));
		lowerThird.color = QT_UTF8(obs_data_get_string(item, "color"));
		lowerThird.top = obs_data_get_bool(item, "top");
		lowerThird.seconds = (int)obs_data_get_int(item, "seconds");
		if (!lowerThird.id.isEmpty()) {
			list.push_back(std::move(lowerThird));
		}
	}
}

void LowerThirds::Save() const
{
	OBSDataArrayAutoRelease saved = obs_data_array_create();
	for (const LowerThird &lowerThird : list) {
		OBSDataAutoRelease item = obs_data_create();
		obs_data_set_string(item, "id", QT_TO_UTF8(lowerThird.id));
		obs_data_set_string(item, "name", QT_TO_UTF8(lowerThird.name));
		obs_data_set_string(item, "detail", QT_TO_UTF8(lowerThird.detail));
		obs_data_set_string(item, "style", QT_TO_UTF8(lowerThird.style));
		obs_data_set_string(item, "color", QT_TO_UTF8(lowerThird.color));
		obs_data_set_bool(item, "top", lowerThird.top);
		obs_data_set_int(item, "seconds", lowerThird.seconds);
		obs_data_array_push_back(saved, item);
	}

	OBSDataAutoRelease data = obs_data_create();
	obs_data_set_array(data, "lowerThirds", saved);
	if (!obs_data_save_json_safe(data, QT_TO_UTF8(ConfigPath()), "tmp", "bak")) {
		blog(LOG_ERROR, "[lower-thirds] Could not save the list");
	}
}

const LowerThird *LowerThirds::Find(const QString &id) const
{
	auto it = std::find_if(list.begin(), list.end(), [&id](const LowerThird &item) { return item.id == id; });
	return it == list.end() ? nullptr : &*it;
}

void LowerThirds::Update(LowerThird lowerThird)
{
	auto it = std::find_if(list.begin(), list.end(),
			       [&lowerThird](const LowerThird &item) { return item.id == lowerThird.id; });
	if (it != list.end()) {
		*it = std::move(lowerThird);
	} else {
		lowerThird.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
		list.push_back(std::move(lowerThird));
	}
	Save();
	emit ListChanged();
}

void LowerThirds::Remove(const QString &id)
{
	if (Shown() == id) {
		Hide();
	}
	list.erase(std::remove_if(list.begin(), list.end(), [&id](const LowerThird &item) { return item.id == id; }),
		   list.end());
	Save();
	emit ListChanged();
}

void LowerThirds::Show(const QString &id)
{
	const LowerThird *lowerThird = Find(id);
	if (!lowerThird || !Supported()) {
		return;
	}
	if (shown.isEmpty() && !leaveTimer.isActive()) {
		Open(*lowerThird);
	} else {
		/* First the one that is on screen leaves. */
		if (!leaveTimer.isActive()) {
			Hide();
		}
		next = id;
	}
	emit ShownChanged();
}

void LowerThirds::Open(const LowerThird &lowerThird)
{
	OBSSourceAutoRelease current = obs_frontend_get_current_scene();
	if (!current) {
		return;
	}
	OBSSource source = FindSource();
	if (!source) {
		source = CreateSource();
	}
	if (!source) {
		return;
	}
	if (!vertical) {
		OBSDataAutoRelease settings = PageSettings(1080, 1920);
		OBSSourceAutoRelease created = obs_source_create_private(browserId, "Lower third 9:16", settings);
		vertical = created.Get();
	}
	if (vertical) {
		VerticalTwins::Set(this, {{source, vertical}});
	}

	PlaceInScene(obs_scene_from_source(current), source);
	SetPage(PageUrl(lowerThird));

	shown = lowerThird.id;
	if (lowerThird.seconds) {
		offTimer.start(lowerThird.seconds * 1000);
	}
}

void LowerThirds::Hide()
{
	next.clear();
	if (!shown.isEmpty()) {
		shown.clear();
		offTimer.stop();
		SendLeave(FindSource());
		SendLeave(vertical);
		leaveTimer.start(leaveDuration);
	}
	emit ShownChanged();
}

void LowerThirds::Left()
{
	const LowerThird *lowerThird = Find(next);
	next.clear();
	if (lowerThird) {
		Open(*lowerThird);
	} else {
		/* So that it does not come back when the program opens again. */
		SetPage(emptyPage);
	}
	emit ShownChanged();
}

void LowerThirds::SetPage(const QString &url)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "url", QT_TO_UTF8(url));
	if (OBSSource source = FindSource()) {
		obs_source_update(source, settings);
	}
	if (vertical) {
		obs_source_update(vertical, settings);
	}
}

void LowerThirds::Reset()
{
	offTimer.stop();
	leaveTimer.stop();
	shown.clear();
	next.clear();
	/* The program may have closed with one on screen. */
	SetPage(emptyPage);
	emit ShownChanged();
}

} // namespace JCStream
