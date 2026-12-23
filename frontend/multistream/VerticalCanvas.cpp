#include "VerticalCanvas.hpp"

#include <graphics/matrix4.h>
#include <util/platform.h>

#include <algorithm>
#include <atomic>

namespace JCStream {

namespace {

constexpr const char *sourceId = "jcstream_vertical_program";

struct ProgramSource {
	std::atomic<bool> crop = true;
	std::atomic<float> position = 0.5f;
	std::atomic<uint32_t> width = 0;
	std::atomic<uint32_t> height = 0;
};

void UpdateSource(void *data, obs_data_t *settings)
{
	auto source = static_cast<ProgramSource *>(data);
	source->crop = obs_data_get_bool(settings, "crop");
	source->position = std::clamp((float)obs_data_get_double(settings, "position"), 0.0f, 1.0f);
	source->width = (uint32_t)obs_data_get_int(settings, "width");
	source->height = (uint32_t)obs_data_get_int(settings, "height");
}

void RenderSource(void *data, gs_effect_t *)
{
	auto source = static_cast<ProgramSource *>(data);

	obs_video_info program;
	if (!obs_get_video_info(&program) || !program.base_width || !program.base_height) {
		return;
	}

	const float width = (float)source->width;
	const float height = (float)source->height;
	const float scaleX = width / (float)program.base_width;
	const float scaleY = height / (float)program.base_height;
	const bool crop = source->crop;
	const float scale = crop ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);

	const float extraX = width - (float)program.base_width * scale;
	const float extraY = height - (float)program.base_height * scale;

	gs_matrix_push();
	gs_matrix_translate3f(extraX * (crop ? source->position.load() : 0.5f), extraY * 0.5f, 0.0f);
	gs_matrix_scale3f(scale, scale, 1.0f);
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
