#include "SceneButtons.hpp"
#include "Countdown.hpp"
#include "WorshipScenes.hpp"

#include <OBSApp.hpp>
#include <multistream/VerticalTwins.hpp>

#include <qt-wrappers.hpp>

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "moc_SceneButtons.cpp"

namespace JCStream {

namespace {

constexpr const char *imageId = "image_source";
constexpr const char *cardMark = "jcstream_ready";
constexpr const char *labelMark = "jcstream_label";
constexpr const char *panelMark = "jcstream_panel";
constexpr const char *configSection = "JCStream";
constexpr const char *pictureDirectory = "jc-stream/ready-scenes";
constexpr int fadeDuration = 700;

constexpr QSize horizontalSize(1920, 1080);
constexpr QSize verticalSize(1080, 1920);

OBSDataAutoRelease ToData(const ReadyScene &scene)
{
	OBSDataAutoRelease data = obs_data_create();
	obs_data_set_string(data, "design", QT_TO_UTF8(scene.design));
	obs_data_set_string(data, "title", QT_TO_UTF8(scene.title));
	obs_data_set_string(data, "detail", QT_TO_UTF8(scene.detail));
	obs_data_set_string(data, "background", QT_TO_UTF8(scene.background.name()));
	obs_data_set_string(data, "ornament", QT_TO_UTF8(scene.ornament.name()));
	obs_data_set_string(data, "picture", QT_TO_UTF8(scene.picture));
	obs_data_set_string(data, "logo", QT_TO_UTF8(scene.logo));
	obs_data_set_int(data, "logo_place", (int)scene.logoPlace);
	obs_data_set_int(data, "logo_size", scene.logoSize);
	return data;
}

ReadyScene FromData(obs_data_t *data)
{
	ReadyScene scene;
	scene.design = QT_UTF8(obs_data_get_string(data, "design"));
	scene.title = QT_UTF8(obs_data_get_string(data, "title"));
	scene.detail = QT_UTF8(obs_data_get_string(data, "detail"));
	scene.background = QColor(QT_UTF8(obs_data_get_string(data, "background")));
	scene.ornament = QColor(QT_UTF8(obs_data_get_string(data, "ornament")));
	scene.picture = QT_UTF8(obs_data_get_string(data, "picture"));
	scene.logo = QT_UTF8(obs_data_get_string(data, "logo"));
	scene.logoPlace = (ReadyScene::LogoPlace)obs_data_get_int(data, "logo_place");
	scene.logoSize = (int)obs_data_get_int(data, "logo_size");
	return scene;
}

ReadyScene ReadCard(obs_source_t *card)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(card);
	OBSDataAutoRelease data = obs_data_get_obj(settings, cardMark);
	return FromData(data);
}

void WriteCard(obs_source_t *card, const ReadyScene &scene)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(card);
	obs_data_set_obj(settings, cardMark, ToData(scene));
}

OBSSource FindCard(obs_source_t *scene)
{
	OBSSource found;
	auto find = [](obs_scene_t *, obs_sceneitem_t *item, void *data) {
		obs_source_t *source = obs_sceneitem_get_source(item);
		OBSDataAutoRelease settings = obs_source_get_private_settings(source);
		if (!obs_data_has_user_value(settings, cardMark)) {
			return true;
		}
		*static_cast<OBSSource *>(data) = source;
		return false;
	};
	obs_scene_enum_items(obs_scene_from_source(scene), find, &found);
	return found;
}

QString PicturePath(obs_source_t *card, bool vertical)
{
	BPtr<char> directory = GetAppConfigPathPtr(pictureDirectory);
	return QStringLiteral("%1/%2-%3.png")
		.arg(QT_UTF8(directory), QT_UTF8(obs_source_get_uuid(card)), vertical ? "vertical" : "horizontal");
}

bool SavePictures(obs_source_t *card, const ReadyScene &scene)
{
	bool saved = true;
	for (bool vertical : {false, true}) {
		const QString path = PicturePath(card, vertical);
		QDir().mkpath(QFileInfo(path).path());
		/* A high quality means less compression, which is several times faster. */
		saved = DrawReadyScene(scene, vertical ? verticalSize : horizontalSize).save(path, "PNG", 80) && saved;
	}
	if (!saved) {
		blog(LOG_ERROR, "[scene-buttons] Could not save the pictures of '%s'", obs_source_get_name(card));
	}
	return saved;
}

/** Also loads the picture again. */
void ShowPicture(obs_source_t *card)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "file", QT_TO_UTF8(PicturePath(card, false)));
	obs_source_update(card, settings);
}

QString UnusedName(const QString &name)
{
	QString candidate = name;
	for (int i = 2; OBSSourceAutoRelease(obs_get_source_by_name(QT_TO_UTF8(candidate))); i++) {
		candidate = QStringLiteral("%1 %2").arg(name).arg(i);
	}
	return candidate;
}

void PlaceCard(obs_scene_t *scene, obs_source_t *card)
{
	obs_sceneitem_t *item = obs_scene_add(scene, card);
	if (!item) {
		return;
	}
	obs_video_info video = {};
	obs_get_video_info(&video);
	vec2 size;
	vec2_set(&size, (float)video.base_width, (float)video.base_height);
	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_SCALE_INNER);
	obs_sceneitem_set_bounds(item, &size);
	/* It covers the whole picture, so a click on the preview would move it by accident. */
	obs_sceneitem_set_locked(item, true);
}

SceneButtons::Item Describe(obs_source_t *scene)
{
	const QString label = SceneButtons::Label(scene);
	return {scene, FindCard(scene), label.isEmpty() ? QT_UTF8(obs_source_get_name(scene)) : label};
}

/** All of them, except the moments of the service, which have their own buttons. */
std::vector<SceneButtons::Item> AllScenes()
{
	std::vector<SceneButtons::Item> list;
	obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);
	for (size_t i = 0; i < scenes.sources.num; i++) {
		obs_source_t *scene = scenes.sources.array[i];
		if (WorshipScenes::IsMoment(scene)) {
			continue;
		}
		list.push_back(Describe(scene));
	}
	obs_frontend_source_list_free(&scenes);
	return list;
}

bool IsInPanel(const SceneButtons::Item &item)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(item.scene);
	/* The ready-made ones start with a button. */
	return obs_data_has_user_value(settings, panelMark) ? obs_data_get_bool(settings, panelMark)
							    : item.card != nullptr;
}

} // namespace

SceneButtons::SceneButtons(QObject *parent) : QObject(parent)
{
	obs_frontend_add_event_callback(FrontendEvent, this);
	renamed.Connect(obs_get_signal_handler(), "source_rename", SourceRenamed, this);
	ResetCards();
}

SceneButtons::~SceneButtons()
{
	obs_frontend_remove_event_callback(FrontendEvent, this);
	VerticalTwins::Clear(this);
}

void SceneButtons::FrontendEvent(enum obs_frontend_event event, void *data)
{
	auto scenes = static_cast<SceneButtons *>(data);

	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		emit scenes->CurrentChanged();
		break;
	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		if (!scenes->adding) {
			scenes->ResetCards();
			emit scenes->ListChanged();
		}
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
	case OBS_FRONTEND_EVENT_EXIT:
		VerticalTwins::Clear(scenes);
		scenes->verticalCards.clear();
		break;
	default:
		break;
	}
}

void SceneButtons::SourceRenamed(void *data, calldata_t *)
{
	/* It can come from any thread. */
	QMetaObject::invokeMethod(static_cast<SceneButtons *>(data), &SceneButtons::ListChanged, Qt::QueuedConnection);
}

std::vector<SceneButtons::Item> SceneButtons::List() const
{
	std::vector<Item> list;
	for (Item &item : AllScenes()) {
		if (IsInPanel(item)) {
			list.push_back(std::move(item));
		}
	}
	return list;
}

std::optional<SceneButtons::Item> SceneButtons::Find(const QString &uuid)
{
	for (Item &item : AllScenes()) {
		if (item.Uuid() == uuid) {
			return std::move(item);
		}
	}
	return std::nullopt;
}

std::vector<SceneButtons::Item> SceneButtons::Available() const
{
	std::vector<Item> list;
	for (Item &item : AllScenes()) {
		if (!IsInPanel(item)) {
			list.push_back(std::move(item));
		}
	}
	return list;
}

std::vector<SceneButtons::Item> SceneButtons::Everything()
{
	std::vector<Item> list;
	obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);
	for (size_t i = 0; i < scenes.sources.num; i++) {
		if (WorshipScenes::IsMoment(scenes.sources.array[i])) {
			list.push_back(Describe(scenes.sources.array[i]));
		}
	}
	obs_frontend_source_list_free(&scenes);
	for (Item &item : AllScenes()) {
		list.push_back(std::move(item));
	}
	return list;
}

bool SceneButtons::FillsScreen(obs_source_t *scene)
{
	return FindCard(scene) || WorshipScenes::IsVerse(scene) || Countdown::IsCountdown(scene);
}

QString SceneButtons::Label(obs_source_t *scene)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(scene);
	return QT_UTF8(obs_data_get_string(settings, labelMark));
}

void SceneButtons::SetLabel(obs_source_t *scene, const QString &label)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(scene);
	obs_data_set_string(settings, labelMark, QT_TO_UTF8(label));
	obs_frontend_save();
	emit ListChanged();
}

void SceneButtons::SetInPanel(obs_source_t *scene, bool inPanel)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(scene);
	obs_data_set_bool(settings, panelMark, inPanel);
	obs_frontend_save();
	emit ListChanged();
}

ReadyScene SceneButtons::FromDesign(const ReadySceneDesign &design)
{
	/* Only the logo is taken from what was saved. */
	config_t *config = App()->GetUserConfig();
	OBSDataAutoRelease saved;
	if (const char *json = config_get_string(config, configSection, "ReadySceneLogo")) {
		saved = obs_data_create_from_json(json);
	}

	ReadyScene scene = saved ? FromData(saved) : ReadyScene();
	scene.design = design.id;
	scene.title = QTStr(design.title);
	scene.detail = QTStr(design.detail);
	scene.background = QColor(design.background);
	scene.ornament = QColor(design.ornament);
	scene.picture.clear();
	return scene;
}

void SceneButtons::Add(const std::vector<const ReadySceneDesign *> &designs)
{
	adding = true;
	/* Each new scene goes to the list right below the current one, so the last one goes first. */
	for (auto it = designs.rbegin(); it != designs.rend(); ++it) {
		const QString name = UnusedName(QTStr((*it)->name));
		const QString cardName =
			UnusedName(QStringLiteral("%1 (%2)").arg(name, QTStr("JCStream.Ready.Picture")));

		OBSSourceAutoRelease card = obs_source_create(imageId, QT_TO_UTF8(cardName), nullptr, nullptr);
		if (!card) {
			continue;
		}
		const ReadyScene content = FromDesign(**it);
		WriteCard(card, content);
		Redraw(card, content);

		OBSSceneAutoRelease scene = obs_scene_create(QT_TO_UTF8(name));
		PlaceCard(scene, card);
		WorshipScenes::AddConsoles(scene);
		OBSDataAutoRelease data = obs_source_get_private_settings(obs_scene_get_source(scene));
		obs_data_set_string(data, "transition", obs_source_get_display_name("fade_transition"));
		obs_data_set_int(data, "transition_duration", fadeDuration);
	}

	adding = false;

	ResetCards();
	obs_frontend_save();
	emit ListChanged();
}

bool SceneButtons::Redraw(obs_source_t *card, const ReadyScene &scene)
{
	const bool saved = SavePictures(card, scene);
	ShowPicture(card);
	verticalCards.erase(QT_UTF8(obs_source_get_uuid(card)));
	return saved;
}

ReadyScene SceneButtons::Read(const Item &item)
{
	return ReadCard(item.card);
}

bool SceneButtons::Update(const Item &item, const ReadyScene &scene)
{
	const bool saved = Redraw(item.card, scene);
	if (saved) {
		WriteCard(item.card, scene);
	}
	ResetCards();
	obs_frontend_save();
	return saved;
}

bool SceneButtons::SetLogoForAll(const ReadyScene &from)
{
	OBSDataAutoRelease data = ToData(from);
	config_t *config = App()->GetUserConfig();
	config_set_string(config, configSection, "ReadySceneLogo", obs_data_get_json(data));
	config_save_safe(config, "tmp", nullptr);

	bool saved = true;
	for (const Item &item : AllScenes()) {
		if (!item.card) {
			continue;
		}
		ReadyScene scene = Read(item);
		if (scene.logo == from.logo && scene.logoPlace == from.logoPlace && scene.logoSize == from.logoSize) {
			continue;
		}
		scene.logo = from.logo;
		scene.logoPlace = from.logoPlace;
		scene.logoSize = from.logoSize;
		if (Redraw(item.card, scene)) {
			WriteCard(item.card, scene);
		} else {
			saved = false;
		}
	}
	ResetCards();
	obs_frontend_save();
	return saved;
}

void SceneButtons::Show(obs_source_t *scene)
{
	obs_frontend_set_current_scene(scene);
}

void SceneButtons::ResetCards()
{
	std::vector<VerticalTwins::Twin> twins;
	std::map<QString, OBSSource> used;
	for (const Item &item : AllScenes()) {
		if (!item.card) {
			continue;
		}
		const QString horizontalPath = PicturePath(item.card, false);
		const QString verticalPath = PicturePath(item.card, true);
		OBSDataAutoRelease settings = obs_source_get_settings(item.card);
		/* The scenes may come from another computer, or the card from a copy of another one. */
		const bool moved = horizontalPath != QT_UTF8(obs_data_get_string(settings, "file"));
		const bool missing = !QFile::exists(horizontalPath) || !QFile::exists(verticalPath);
		if (missing) {
			Redraw(item.card, Read(item));
		} else if (moved) {
			ShowPicture(item.card);
		}

		const QString uuid = QT_UTF8(obs_source_get_uuid(item.card));
		OBSSource vertical = verticalCards[uuid];
		if (!vertical) {
			OBSDataAutoRelease verticalSettings = obs_data_create();
			obs_data_set_string(verticalSettings, "file", QT_TO_UTF8(verticalPath));
			OBSSourceAutoRelease created =
				obs_source_create_private(imageId, "JC Stream 9:16", verticalSettings);
			vertical = created.Get();
		}
		if (vertical) {
			used[uuid] = vertical;
			twins.push_back({item.card, vertical});
		}
	}
	verticalCards = std::move(used);
	VerticalTwins::Set(this, twins);
}

} // namespace JCStream
