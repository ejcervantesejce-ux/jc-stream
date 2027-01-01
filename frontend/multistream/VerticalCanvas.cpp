#include "VerticalCanvas.hpp"
#include "FaceFinder.hpp"
#include "SubjectFollower.hpp"
#include "VerticalTwins.hpp"

#include <worship/OverlayOutput.hpp>

#include <graphics/matrix4.h>
#include <util/platform.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <string_view>
#include <vector>

namespace JCStream {

namespace {

constexpr const char *sourceId = "jcstream_vertical_program";

/* Size of the images where the faces are searched. The time grows with the area. */
constexpr uint32_t searchWidth = 640;
constexpr uint32_t searchHeight = 360;
constexpr float searchInterval = 0.15f;
/* Part of the time of a processor core that can be spent searching. */
constexpr float maxSearchLoad = 0.25f;

/** Each scene has its own, because during a transition two of them are visible. */
struct SceneFollower {
	OBSWeakSource scene;
	SubjectFollower follower;
	uint64_t lastFrame = 0;
};

struct ProgramSource {
	std::atomic<Framing> framing = Framing::Crop;
	std::atomic<float> position = 0.5f;
	std::atomic<bool> chooseSubject = false;
	std::atomic<bool> seesSubject = false;
	std::atomic<uint32_t> width = 0;
	std::atomic<uint32_t> height = 0;

	/* Images of the two scenes of a transition. */
	gs_texrender_t *scenes[2] = {};

	/* The rest is only used by the graphics thread, and only to follow someone. */
	std::vector<SceneFollower> followers;
	std::unique_ptr<FaceFinder> finder;
	gs_texrender_t *searchRender = nullptr;
	gs_stagesurf_t *searchSurface = nullptr;
	/* Scene of the image being searched, and when it was drawn. */
	OBSWeakSource searchScene;
	uint64_t searchTime = 0;
	enum class Search { Idle, Staged, Running } search = Search::Idle;
	uint64_t frame = 0;
	float elapsed = 0.0f;

	~ProgramSource()
	{
		obs_enter_graphics();
		for (gs_texrender_t *scene : scenes) {
			gs_texrender_destroy(scene);
		}
		gs_texrender_destroy(searchRender);
		gs_stagesurface_destroy(searchSurface);
		obs_leave_graphics();
	}
};

void UpdateSource(void *data, obs_data_t *settings)
{
	auto source = static_cast<ProgramSource *>(data);
	const Framing framing = (Framing)obs_data_get_int(settings, "framing");
	const float position = std::clamp((float)obs_data_get_double(settings, "position"), 0.0f, 1.0f);
	const bool moved = source->position.exchange(position) != position;
	const bool changed = source->framing.exchange(framing) != framing;
	if (moved || changed) {
		source->chooseSubject = true;
	}
	source->width = (uint32_t)obs_data_get_int(settings, "width");
	source->height = (uint32_t)obs_data_get_int(settings, "height");
}

/** Part of the width of the program that fits in the canvas when it is cropped. */
float VisibleWidth(const ProgramSource *source, const obs_video_info &program)
{
	const float visible = (float)source->width / (float)source->height * (float)program.base_height;
	return std::min(visible / (float)program.base_width, 1.0f);
}

/** The position chosen by the user, as the center of the picture. */
float FixedCenter(const ProgramSource *source, float visible)
{
	return visible * 0.5f + source->position * (1.0f - visible);
}

/**
 * Places something with the size of the program on the vertical canvas.
 *
 * @param center part of the width of the program that goes in the center when cropping
 */
void ApplyFraming(const ProgramSource *source, const obs_video_info &program, Framing framing, float center)
{
	const float width = (float)source->width;
	const float height = (float)source->height;
	const float scaleX = width / (float)program.base_width;
	const float scaleY = height / (float)program.base_height;
	const bool crop = framing != Framing::Fit;
	const float scale = crop ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);

	const float programWidth = (float)program.base_width * scale;
	const float extraX = width - programWidth;
	const float extraY = height - (float)program.base_height * scale;

	const float x = crop && extraX < 0.0f ? std::clamp(width * 0.5f - center * programWidth, extraX, 0.0f)
					      : extraX * 0.5f;

	gs_matrix_translate3f(x, extraY * 0.5f, 0.0f);
	gs_matrix_scale3f(scale, scale, 1.0f);
}

SceneFollower &FollowerOf(ProgramSource *source, obs_source_t *scene)
{
	auto &followers = source->followers;
	followers.erase(std::remove_if(followers.begin(), followers.end(),
				       [](const SceneFollower &item) { return obs_weak_source_expired(item.scene); }),
			followers.end());

	for (SceneFollower &item : followers) {
		if (obs_weak_source_references_source(item.scene, scene)) {
			return item;
		}
	}
	followers.push_back({OBSGetWeakRef(scene)});
	return followers.back();
}

/** Where to put the center of the picture of the scene. Call it once per frame. */
float Center(ProgramSource *source, const obs_video_info &program, obs_source_t *scene)
{
	const float visible = VisibleWidth(source, program);
	const float fixed = FixedCenter(source, visible);
	if (source->framing != Framing::Follow) {
		return fixed;
	}

	SceneFollower &item = FollowerOf(source, scene);
	if (item.lastFrame + 1 < source->frame) {
		item.follower.Appear();
	}
	item.lastFrame = source->frame;

	item.follower.Tick(source->elapsed, visible);
	if (!item.follower.HasSubject()) {
		item.follower.Place(fixed);
	}
	source->seesSubject = item.follower.SeesSubject();
	return item.follower.Center();
}

/** Only the scenes with a camera, or a video, can have someone who moves. */
bool HasCamera(obs_source_t *scene)
{
	bool found = false;
	auto find = [](obs_source_t *, obs_source_t *child, void *data) {
		if ((obs_source_get_output_flags(child) & OBS_SOURCE_ASYNC_VIDEO) == OBS_SOURCE_ASYNC_VIDEO) {
			*static_cast<bool *>(data) = true;
		}
	};
	obs_source_enum_active_tree(scene, find, &found);
	return found;
}

/** Draws the scene in a small image, to search it for faces. */
void StageSearch(ProgramSource *source, const obs_video_info &program, obs_source_t *scene)
{
	if (!source->searchRender) {
		source->searchRender = gs_texrender_create(GS_BGRA, GS_ZS_NONE);
		source->searchSurface = gs_stagesurface_create(searchWidth, searchHeight, GS_BGRA);
	}
	gs_texrender_reset(source->searchRender);
	if (!gs_texrender_begin_with_color_space(source->searchRender, searchWidth, searchHeight, GS_CS_SRGB)) {
		return;
	}

	vec4 black;
	vec4_set(&black, 0.0f, 0.0f, 0.0f, 1.0f);
	gs_clear(GS_CLEAR_COLOR, &black, 0.0f, 0);
	gs_ortho(0.0f, (float)program.base_width, 0.0f, (float)program.base_height, -100.0f, 100.0f);

	gs_blend_state_push();
	gs_reset_blend_state();
	VerticalTwins::RenderWithoutHorizontal(scene);
	gs_blend_state_pop();
	gs_texrender_end(source->searchRender);

	gs_stage_texture(source->searchSurface, gs_texrender_get_texture(source->searchRender));
	source->searchScene = OBSGetWeakRef(scene);
	source->searchTime = obs_get_video_frame_time();
	source->search = ProgramSource::Search::Staged;
}

/**
 * Advances the search for faces, which takes several frames.
 *
 * @param scene the one that is on air, or that is going to be
 */
void SearchFaces(ProgramSource *source, const obs_video_info &program, obs_source_t *scene)
{
	using Search = ProgramSource::Search;

	if (source->framing != Framing::Follow) {
		return;
	}
	if (!source->finder) {
		source->finder = std::make_unique<FaceFinder>();
	}
	if (source->chooseSubject.exchange(false)) {
		for (SceneFollower &item : source->followers) {
			item.follower.Forget();
		}
	}

	const float age = (float)(obs_get_video_frame_time() - source->searchTime) / 1000000000.0f;

	if (source->search == Search::Staged) {
		uint8_t *data;
		uint32_t linesize;
		if (gs_stagesurface_map(source->searchSurface, &data, &linesize)) {
			source->finder->Start(data, linesize, searchWidth, searchHeight);
			gs_stagesurface_unmap(source->searchSurface);
			source->search = Search::Running;
		} else {
			source->search = Search::Idle;
		}
		return;
	}

	if (source->search == Search::Running) {
		const auto faces = source->finder->Take();
		if (!faces) {
			return;
		}
		source->search = Search::Idle;
		if (OBSSource searched = OBSGetStrongRef(source->searchScene)) {
			const float fixed = FixedCenter(source, VisibleWidth(source, program));
			SubjectFollower &follower = FollowerOf(source, searched).follower;
			follower.Update(*faces, age, follower.HasSubject() ? follower.Center() : fixed);
		}
	}

	const bool changed = !obs_weak_source_references_source(source->searchScene, scene);
	const float interval = std::max(searchInterval, source->finder->Seconds() / maxSearchLoad);
	if ((changed || age >= interval) && HasCamera(scene)) {
		StageSearch(source, program, scene);
	}
}

/** The scenes that cannot lose their sides, such as a countdown, are always shown whole. */
Framing FramingOf(const ProgramSource *source, obs_source_t *scene)
{
	OBSDataAutoRelease settings = obs_source_get_private_settings(scene);
	return obs_data_get_bool(settings, VerticalCanvas::wholeMark) ? Framing::Fit : source->framing.load();
}

/** Draws a scene with the vertical version of its lyrics, and adds the result to the canvas. */
void RenderScene(ProgramSource *source, const obs_video_info &program, size_t index, obs_source_t *scene, float opacity)
{
	const uint32_t width = source->width;
	const uint32_t height = source->height;
	const float center = Center(source, program, scene);

	gs_texrender_t *&texrender = source->scenes[index];
	if (!texrender) {
		texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	}
	gs_texrender_reset(texrender);
	if (!gs_texrender_begin_with_color_space(texrender, width, height, GS_CS_SRGB)) {
		return;
	}

	vec4 black;
	vec4_set(&black, 0.0f, 0.0f, 0.0f, 1.0f);
	gs_clear(GS_CLEAR_COLOR, &black, 0.0f, 0);
	gs_ortho(0.0f, (float)width, 0.0f, (float)height, -100.0f, 100.0f);

	gs_blend_state_push();
	gs_reset_blend_state();

	gs_matrix_push();
	ApplyFraming(source, program, FramingOf(source, scene), center);
	VerticalTwins::RenderWithoutHorizontal(scene);
	gs_matrix_pop();
	VerticalTwins::RenderVertical(scene, (float)width, (float)height);

	gs_blend_state_pop();
	gs_texrender_end(texrender);

	gs_texture_t *texture = gs_texrender_get_texture(texrender);
	if (!texture) {
		return;
	}

	const bool previous = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);

	gs_effect_t *effect = obs_get_base_effect(OBS_EFFECT_DEFAULT);
	gs_effect_set_texture_srgb(gs_effect_get_param_by_name(effect, "image"), texture);
	gs_effect_set_float(gs_effect_get_param_by_name(effect, "multiplier"), opacity);

	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_ONE);
	while (gs_effect_loop(effect, "DrawMultiply")) {
		gs_draw_sprite(texture, 0, 0, 0);
	}
	gs_blend_state_pop();

	gs_enable_framebuffer_srgb(previous);
}

/** The transitions that look the same when the scenes are drawn one by one. */
bool IsSimpleTransition(obs_source_t *transition)
{
	const std::string_view id = obs_source_get_unversioned_id(transition);
	return id == "fade_transition" || id == "cut_transition";
}

/**
 * Draws the scenes one by one, instead of the finished program. The program
 * is usually 1080p, and its vertical crop is only 607 pixels wide. Drawing the
 * scene again takes the crop from the camera at its own resolution, and allows
 * replacing the lyrics with their vertical version.
 *
 * Returns false during the transitions that cannot be drawn this way.
 */
bool RenderScenes(ProgramSource *source, const obs_video_info &program)
{
	OBSSourceAutoRelease output = obs_get_output_source(0);
	if (!output) {
		return false;
	}

	if (obs_source_get_type(output) != OBS_SOURCE_TYPE_TRANSITION) {
		SearchFaces(source, program, output);
		RenderScene(source, program, 0, output, 1.0f);
		return true;
	}

	const float progress = obs_transition_get_time(output);
	if (progress >= 1.0f) {
		OBSSourceAutoRelease scene = obs_transition_get_active_source(output);
		if (!scene) {
			return false;
		}
		SearchFaces(source, program, scene);
		RenderScene(source, program, 0, scene, 1.0f);
		return true;
	}

	OBSSourceAutoRelease from = obs_transition_get_source(output, OBS_TRANSITION_SOURCE_A);
	OBSSourceAutoRelease to = obs_transition_get_source(output, OBS_TRANSITION_SOURCE_B);
	/* The horizontal lyrics would be cropped, so with them it is always a fade. */
	const bool hasTwins = (from && VerticalTwins::SceneHasTwins(from)) || (to && VerticalTwins::SceneHasTwins(to));
	if (!hasTwins && !IsSimpleTransition(output)) {
		return false;
	}
	if (to) {
		SearchFaces(source, program, to);
	}
	if (from) {
		RenderScene(source, program, 0, from, 1.0f - progress);
	}
	if (to) {
		RenderScene(source, program, 1, to, progress);
	}
	return true;
}

void RenderSource(void *data, gs_effect_t *)
{
	auto source = static_cast<ProgramSource *>(data);

	obs_video_info program;
	if (!obs_get_video_info(&program) || !program.base_width || !program.base_height || !source->width ||
	    !source->height) {
		return;
	}

	source->frame++;
	if (RenderScenes(source, program)) {
		OverlayOutput::RenderVertical((float)source->width, (float)source->height);
		return;
	}

	/* Both scenes are in the same picture, so each has it for half of the time. */
	float center = FixedCenter(source, VisibleWidth(source, program));
	OBSSourceAutoRelease output = obs_get_output_source(0);
	if (output && obs_source_get_type(output) == OBS_SOURCE_TYPE_TRANSITION) {
		OBSSourceAutoRelease from = obs_transition_get_source(output, OBS_TRANSITION_SOURCE_A);
		OBSSourceAutoRelease to = obs_transition_get_source(output, OBS_TRANSITION_SOURCE_B);
		const float fromCenter = from ? Center(source, program, from) : center;
		const float toCenter = to ? Center(source, program, to) : center;
		center = obs_transition_get_time(output) < 0.5f ? fromCenter : toCenter;
	}

	gs_matrix_push();
	ApplyFraming(source, program, source->framing, center);
	obs_render_main_texture();
	gs_matrix_pop();
}

void RegisterSource()
{
	static bool registered = false;
	if (registered) {
		return;
	}
	registered = true;

	obs_source_info info = {};
	info.id = sourceId;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB | OBS_SOURCE_CAP_DISABLED;
	info.get_name = [](void *) {
		return "JC Stream Vertical";
	};
	info.create = [](obs_data_t *settings, obs_source_t *) -> void * {
		auto source = new ProgramSource;
		UpdateSource(source, settings);
		return source;
	};
	info.destroy = [](void *data) {
		delete static_cast<ProgramSource *>(data);
	};
	info.update = UpdateSource;
	info.get_width = [](void *data) -> uint32_t {
		return static_cast<ProgramSource *>(data)->width;
	};
	info.get_height = [](void *data) -> uint32_t {
		return static_cast<ProgramSource *>(data)->height;
	};
	info.video_tick = [](void *data, float seconds) {
		static_cast<ProgramSource *>(data)->elapsed = seconds;
		VerticalTwins::Tick();
	};
	info.video_render = RenderSource;
	obs_register_source(&info);
}

} // namespace

bool VerticalCanvas::GetVideoInfo(uint32_t width, uint32_t height, obs_video_info &ovi)
{
	if (!obs_get_video_info(&ovi)) {
		return false;
	}

	ovi.base_width = width;
	ovi.base_height = height;
	ovi.output_width = width;
	ovi.output_height = height;
	/* The platforms that take vertical video only accept 8-bit SDR over RTMP. */
	ovi.output_format = VIDEO_FORMAT_NV12;
	ovi.colorspace = VIDEO_CS_709;
	ovi.range = VIDEO_RANGE_PARTIAL;
	return true;
}

VerticalCanvas::VerticalCanvas(uint32_t width, uint32_t height)
{
	RegisterSource();

	obs_video_info ovi;
	const bool hasVideo = GetVideoInfo(width, height, ovi);
	canvas = obs_canvas_create_private("JC Stream Vertical", hasVideo ? &ovi : nullptr, EPHEMERAL);

	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_int(settings, "width", width);
	obs_data_set_int(settings, "height", height);
	source = obs_source_create_private(sourceId, "JC Stream Vertical", settings);
	obs_canvas_set_channel(canvas, 0, source);
}

VerticalCanvas::~VerticalCanvas()
{
	obs_canvas_set_channel(canvas, 0, nullptr);
	obs_canvas_remove(canvas);
}

bool VerticalCanvas::Reset(uint32_t width, uint32_t height)
{
	obs_video_info ovi;
	if (!GetVideoInfo(width, height, ovi) || !obs_canvas_reset_video(canvas, &ovi)) {
		return false;
	}

	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_int(settings, "width", width);
	obs_data_set_int(settings, "height", height);
	obs_source_update(source, settings);
	return true;
}

void VerticalCanvas::SetFraming(Framing framing, double position)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_int(settings, "framing", (int)framing);
	obs_data_set_double(settings, "position", position);
	obs_source_update(source, settings);
}

bool VerticalCanvas::SeesSubject() const
{
	return static_cast<ProgramSource *>(obs_obj_get_data(source))->seesSubject;
}

} // namespace JCStream
