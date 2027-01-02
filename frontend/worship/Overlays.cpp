#include "Overlays.hpp"
#include "OverlayOutput.hpp"
#include "SceneButtons.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QUuid>

#include <algorithm>

#include "moc_Overlays.cpp"

namespace JCStream {

namespace {

constexpr const char *configFile = "jc-stream/overlays.json";
constexpr QSize verticalSize(1080, 1920);

QString ConfigPath()
{
	BPtr<char> path = GetAppConfigPathPtr(configFile);
	return QT_UTF8(path);
}

QString NewId()
{
	return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString Translate(const char *key)
{
	return *key ? QTStr(key) : QString();
}

const char *ShapeName(Overlay::Shape shape)
{
	switch (shape) {
	case Overlay::Shape::Banner:
		return "banner";
	case Overlay::Shape::Frame:
		return "frame";
	case Overlay::Shape::Name:
		break;
	}
	return "name";
}

Overlay::Shape ParseShape(const QString &name)
{
	for (Overlay::Shape shape : {Overlay::Shape::Banner, Overlay::Shape::Frame}) {
		if (name == ShapeName(shape)) {
			return shape;
		}
	}
	return Overlay::Shape::Name;
}

void Show(OverlayOutput::Layer layer, const Overlay &overlay, const OverlayStyle &style)
{
	obs_video_info video = {};
	if (obs_get_video_info(&video)) {
		OverlayOutput::Show(layer,
				    DrawOverlay(overlay, style, QSize((int)video.base_width, (int)video.base_height)),
				    DrawOverlay(overlay, style, verticalSize));
	}
}

} // namespace

Overlays::Overlays(QObject *parent) : QObject(parent)
{
	Load();

	titleTimer.setSingleShot(true);
	connect(&titleTimer, &QTimer::timeout, this, &Overlays::HideTitle);

	obs_frontend_add_event_callback(FrontendEvent, this);
	OverlayOutput::Attach();
}

Overlays::~Overlays()
{
	obs_frontend_remove_event_callback(FrontendEvent, this);
	OverlayOutput::Detach();
}

void Overlays::FrontendEvent(enum obs_frontend_event event, void *data)
{
	auto overlays = static_cast<Overlays *>(data);

	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		overlays->SceneChanged();
		break;
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		/* Unloading the scenes empties all the channels. */
		OverlayOutput::Attach();
		overlays->SceneChanged();
		break;
	case OBS_FRONTEND_EVENT_EXIT:
		OverlayOutput::Detach();
		break;
	default:
		break;
	}
}

void Overlays::Load()
{
	OBSDataAutoRelease data = obs_data_create_from_json_file_safe(QT_TO_UTF8(ConfigPath()), "bak");
	if (!data) {
		const OverlayKit &kit = OverlayKits().front();
		style.kit = kit.id;
		style.background = QColor(kit.background);
		style.ornament = QColor(kit.ornament);
		for (const OverlayTemplate &item : OverlayTemplates()) {
			Overlay overlay;
			overlay.id = NewId();
			overlay.label = QTStr(item.label);
			overlay.shape = item.shape;
			overlay.title = Translate(item.title);
			overlay.detail = Translate(item.detail);
			overlay.seconds = item.seconds;
			list.push_back(std::move(overlay));
		}
		return;
	}

	OBSDataAutoRelease savedStyle = obs_data_get_obj(data, "style");
	style.kit = QT_UTF8(obs_data_get_string(savedStyle, "kit"));
	style.background = QColor(QT_UTF8(obs_data_get_string(savedStyle, "background")));
	style.ornament = QColor(QT_UTF8(obs_data_get_string(savedStyle, "ornament")));
	style.logo = QT_UTF8(obs_data_get_string(savedStyle, "logo"));

	OBSDataArrayAutoRelease saved = obs_data_get_array(data, "overlays");
	for (size_t i = 0; i < obs_data_array_count(saved); i++) {
		OBSDataAutoRelease item = obs_data_array_item(saved, i);
		Overlay overlay;
		overlay.id = QT_UTF8(obs_data_get_string(item, "id"));
		overlay.label = QT_UTF8(obs_data_get_string(item, "label"));
		overlay.shape = ParseShape(QT_UTF8(obs_data_get_string(item, "shape")));
		overlay.title = QT_UTF8(obs_data_get_string(item, "title"));
		overlay.detail = QT_UTF8(obs_data_get_string(item, "detail"));
		overlay.photo = QT_UTF8(obs_data_get_string(item, "photo"));
		overlay.top = obs_data_get_bool(item, "top");
		overlay.seconds = (int)obs_data_get_int(item, "seconds");
		if (!overlay.id.isEmpty()) {
			list.push_back(std::move(overlay));
		}
	}
}

void Overlays::Save() const
{
	OBSDataAutoRelease savedStyle = obs_data_create();
	obs_data_set_string(savedStyle, "kit", QT_TO_UTF8(style.kit));
	obs_data_set_string(savedStyle, "background", QT_TO_UTF8(style.background.name()));
	obs_data_set_string(savedStyle, "ornament", QT_TO_UTF8(style.ornament.name()));
	obs_data_set_string(savedStyle, "logo", QT_TO_UTF8(style.logo));

	OBSDataArrayAutoRelease saved = obs_data_array_create();
	for (const Overlay &overlay : list) {
		OBSDataAutoRelease item = obs_data_create();
		obs_data_set_string(item, "id", QT_TO_UTF8(overlay.id));
		obs_data_set_string(item, "label", QT_TO_UTF8(overlay.label));
		obs_data_set_string(item, "shape", ShapeName(overlay.shape));
		obs_data_set_string(item, "title", QT_TO_UTF8(overlay.title));
		obs_data_set_string(item, "detail", QT_TO_UTF8(overlay.detail));
		obs_data_set_string(item, "photo", QT_TO_UTF8(overlay.photo));
		obs_data_set_bool(item, "top", overlay.top);
		obs_data_set_int(item, "seconds", overlay.seconds);
		obs_data_array_push_back(saved, item);
	}

	OBSDataAutoRelease data = obs_data_create();
	obs_data_set_obj(data, "style", savedStyle);
	obs_data_set_array(data, "overlays", saved);

	if (!obs_data_save_json_safe(data, QT_TO_UTF8(ConfigPath()), "tmp", "bak")) {
		blog(LOG_ERROR, "[overlays] Could not save the list");
	}
}

const Overlay *Overlays::Find(const QString &id) const
{
	auto it = std::find_if(list.begin(), list.end(), [&id](const Overlay &item) { return item.id == id; });
	return it == list.end() ? nullptr : &*it;
}

void Overlays::Update(Overlay overlay)
{
	auto it = std::find_if(list.begin(), list.end(),
			       [&overlay](const Overlay &item) { return item.id == overlay.id; });
	if (it != list.end()) {
		if (it->shape != overlay.shape && IsShown(overlay.id)) {
			/* It would change to the other layer. */
			Toggle(overlay.id);
		}
		*it = std::move(overlay);
		if (IsShown(it->id)) {
			Refresh();
		}
	} else {
		overlay.id = NewId();
		list.push_back(std::move(overlay));
	}
	Save();
	emit ListChanged();
}

void Overlays::Remove(const QString &id)
{
	if (IsShown(id)) {
		Toggle(id);
	}
	list.erase(std::remove_if(list.begin(), list.end(), [&id](const Overlay &item) { return item.id == id; }),
		   list.end());
	Save();
	emit ListChanged();
}

void Overlays::SetStyle(const OverlayStyle &style_)
{
	style = style_;
	Refresh();
	Save();
}

void Overlays::Toggle(const QString &id)
{
	const Overlay *overlay = Find(id);
	if (!overlay) {
		return;
	}
	if (overlay->shape == Overlay::Shape::Frame) {
		frame = frame == id ? QString() : id;
		UpdateFrame();
	} else if (title == id) {
		HideTitle();
	} else {
		title = id;
		ShowTitle(*overlay);
	}
	emit ShownChanged();
}

void Overlays::HideAll()
{
	frame.clear();
	UpdateFrame();
	HideTitle();
}

void Overlays::ShowTitle(const Overlay &overlay)
{
	Show(OverlayOutput::Layer::Title, overlay, style);
	if (overlay.seconds) {
		titleTimer.start(overlay.seconds * 1000);
	} else {
		titleTimer.stop();
	}
}

void Overlays::HideTitle()
{
	titleTimer.stop();
	title.clear();
	OverlayOutput::Hide(OverlayOutput::Layer::Title);
	emit ShownChanged();
}

void Overlays::UpdateFrame()
{
	const Overlay *overlay = Find(frame);
	if (overlay && frameFits) {
		Show(OverlayOutput::Layer::Frame, *overlay, style);
	} else {
		OverlayOutput::Hide(OverlayOutput::Layer::Frame);
	}
}

void Overlays::Refresh()
{
	if (const Overlay *overlay = Find(title)) {
		ShowTitle(*overlay);
	}
	if (Find(frame)) {
		UpdateFrame();
	}
}

void Overlays::SceneChanged()
{
	OBSSourceAutoRelease scene = obs_frontend_get_current_scene();
	const bool fits = !scene || !SceneButtons::FillsScreen(scene);

	/* A name belongs to the person that the other scene showed. A notice can stay if there is a camera. */
	const Overlay *overlay = Find(title);
	if (overlay && (!fits || overlay->shape == Overlay::Shape::Name)) {
		HideTitle();
	}
	if (fits != frameFits) {
		frameFits = fits;
		UpdateFrame();
	}
}

} // namespace JCStream
