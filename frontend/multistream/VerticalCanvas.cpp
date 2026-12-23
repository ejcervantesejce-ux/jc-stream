#include "VerticalCanvas.hpp"
#include "VerticalTwins.hpp"

#include <graphics/matrix4.h>
#include <util/platform.h>

#include <algorithm>
#include <atomic>
#include <string_view>

namespace JCStream {

namespace {

constexpr const char *sourceId = "jcstream_vertical_program";

struct ProgramSource {
	std::atomic<bool> crop = true;
	std::atomic<float> position = 0.5f;
	std::atomic<uint32_t> width = 0;
	std::atomic<uint32_t> height = 0;

	/* Images of the two scenes of a transition. */
	gs_texrender_t *scenes[2] = {};

	~ProgramSource()
	{
		obs_enter_graphics();
		for (gs_texrender_t *scene : scenes) {
			gs_texrender_destroy(scene);
		}
		obs_leave_graphics();
	}
};

void UpdateSource(void *data, obs_data_t *settings)
{
	auto source = static_cast<ProgramSource *>(data);
	source->crop = obs_data_get_bool(settings, "crop");
	source->position = std::clamp((float)obs_data_get_double(settings, "position"), 0.0f, 1.0f);
	source->width = (uint32_t)obs_data_get_int(settings, "width");
	source->height = (uint32_t)obs_data_get_int(settings, "height");
}

/** Places something with the size of the program on the vertical canvas. */
void ApplyFraming(const ProgramSource *source, const obs_video_info &program)
{
	const float width = (float)source->width;
	const float height = (float)source->height;
	const float scaleX = width / (float)program.base_width;
	const float scaleY = height / (float)program.base_height;
	const bool crop = source->crop;
	const float scale = crop ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);

	const float extraX = width - (float)program.base_width * scale;
	const float extraY = height - (float)program.base_height * scale;

	gs_matrix_translate3f(extraX * (crop ? source->position.load() : 0.5f), extraY * 0.5f, 0.0f);
	gs_matrix_scale3f(scale, scale, 1.0f);
}

/** Draws a scene with the vertical version of its lyrics, and adds the result to the canvas. */
void RenderScene(ProgramSource *source, const obs_video_info &program, size_t index, obs_source_t *scene, float opacity)
{
	const uint32_t width = source->width;
	const uint32_t height = source->height;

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
	ApplyFraming(source, program);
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
		RenderScene(source, program, 0, output, 1.0f);
		return true;
	}

	const float progress = obs_transition_get_time(output);
	if (progress >= 1.0f) {
		OBSSourceAutoRelease scene = obs_transition_get_active_source(output);
		if (!scene) {
			return false;
		}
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

	if (RenderScenes(source, program)) {
		return;
	}

	gs_matrix_push();
	ApplyFraming(source, program);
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
	info.video_tick = [](void *, float) {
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

void VerticalCanvas::SetFraming(bool crop, double position)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_bool(settings, "crop", crop);
	obs_data_set_double(settings, "position", position);
	obs_source_update(source, settings);
}

} // namespace JCStream
