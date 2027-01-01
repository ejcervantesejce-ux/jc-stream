#include "OverlayOutput.hpp"

#include <graphics/srgb.h>
#include <obs.hpp>

#include <algorithm>
#include <array>
#include <mutex>
#include <optional>

namespace JCStream::OverlayOutput {

namespace {

constexpr const char *sourceId = "jcstream_overlays";
/* Above the scenes, and away from the ones that OBS uses. */
constexpr uint32_t channel = 40;
constexpr float fadeSeconds = 0.4f;
/** How far the titles rise while they appear, as a part of the height. */
constexpr float rise = 0.012f;

constexpr const char *effectCode = R"(
uniform float4x4 ViewProj;
uniform texture2d image;
uniform float opacity;

sampler_state textureSampler {
	Filter    = Linear;
	AddressU  = Clamp;
	AddressV  = Clamp;
};

struct VertData {
	float4 pos : POSITION;
	float2 uv  : TEXCOORD0;
};

VertData VSDefault(VertData vert_in)
{
	VertData vert_out;
	vert_out.pos = mul(float4(vert_in.pos.xyz, 1.0), ViewProj);
	vert_out.uv = vert_in.uv;
	return vert_out;
}

float4 PSDraw(VertData vert_in) : TARGET
{
	float4 rgba = image.Sample(textureSampler, vert_in.uv);
	return rgba * opacity;
}

technique Draw
{
	pass
	{
		vertex_shader = VSDefault(vert_in);
		pixel_shader = PSDraw(vert_in);
	}
}
)";

/** The two formats, horizontal and vertical. */
using Images = std::array<QImage, 2>;

struct LayerState {
	/** Waits for the current one to leave. */
	std::optional<Images> next;
	Images images;
	/** Whether the image has to be sent to the graphics card. */
	std::array<bool, 2> changed = {};
	std::array<gs_texture_t *, 2> textures = {};
	bool visible = false;
	float opacity = 0.0f;
};

std::mutex mutex;
std::array<LayerState, layerCount> layers;
gs_effect_t *effect = nullptr;
OBSSource source;

/** The graphics card expects it multiplied by the alpha in linear space, and Qt does it on the encoded values. */
QImage Prepare(const QImage &image)
{
	QImage result = image.convertToFormat(QImage::Format_ARGB32);
	gs_premultiply_xyza_srgb_loop(result.bits(), (size_t)result.width() * result.height());
	return result;
}

void Tick(float seconds)
{
	std::lock_guard lock(mutex);
	const float step = seconds / fadeSeconds;
	for (LayerState &layer : layers) {
		if (layer.next && layer.opacity <= 0.0f) {
			layer.images = std::move(*layer.next);
			layer.next.reset();
			layer.changed.fill(true);
			layer.visible = true;
		}
		const bool entering = layer.visible && !layer.next;
		layer.opacity = std::clamp(layer.opacity + (entering ? step : -step), 0.0f, 1.0f);
	}
}

void Render(size_t format, float width, float height)
{
	std::lock_guard lock(mutex);
	if (!effect) {
		effect = gs_effect_create(effectCode, "jcstream_overlays.effect", nullptr);
		if (!effect) {
			return;
		}
	}

	const bool previous = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);

	for (size_t i = 0; i < layers.size(); i++) {
		LayerState &layer = layers[i];
		gs_texture_t *&texture = layer.textures[format];
		if (layer.changed[format]) {
			layer.changed[format] = false;
			gs_texture_destroy(texture);
			const QImage &image = layer.images[format];
			const uint8_t *data = image.constBits();
			texture = image.isNull()
					  ? nullptr
					  : gs_texture_create(image.width(), image.height(), GS_BGRA, 1, &data, 0);
		}
		if (!texture || layer.opacity <= 0.0f) {
			continue;
		}

		/* It starts fast and stops softly. */
		const float left = 1.0f - layer.opacity;
		const float offset = (Layer)i == Layer::Title ? left * left * rise * height : 0.0f;
		gs_effect_set_texture_srgb(gs_effect_get_param_by_name(effect, "image"), texture);
		gs_effect_set_float(gs_effect_get_param_by_name(effect, "opacity"), layer.opacity);
		gs_matrix_push();
		gs_matrix_translate3f(0.0f, offset, 0.0f);
		while (gs_effect_loop(effect, "Draw")) {
			gs_draw_sprite(texture, 0, (uint32_t)width, (uint32_t)height);
		}
		gs_matrix_pop();
	}

	gs_blend_state_pop();
	gs_enable_framebuffer_srgb(previous);
}

void Release()
{
	obs_enter_graphics();
	{
		std::lock_guard lock(mutex);
		for (LayerState &layer : layers) {
			for (gs_texture_t *texture : layer.textures) {
				gs_texture_destroy(texture);
			}
			layer = {};
		}
		gs_effect_destroy(effect);
		effect = nullptr;
	}
	obs_leave_graphics();
}

uint32_t ProgramSize(bool height)
{
	obs_video_info video;
	return obs_get_video_info(&video) ? (height ? video.base_height : video.base_width) : 0;
}

} // namespace

void RegisterTypes()
{
	obs_source_info info = {};
	info.id = sourceId;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB | OBS_SOURCE_CAP_DISABLED;
	info.get_name = [](void *) {
		return "JC Stream Overlays";
	};
	info.create = [](obs_data_t *, obs_source_t *source) -> void * {
		return source;
	};
	info.destroy = [](void *) {
		Release();
	};
	info.get_width = [](void *) {
		return ProgramSize(false);
	};
	info.get_height = [](void *) {
		return ProgramSize(true);
	};
	info.video_tick = [](void *, float seconds) {
		Tick(seconds);
	};
	info.video_render = [](void *, gs_effect_t *) {
		Render(0, (float)ProgramSize(false), (float)ProgramSize(true));
	};
	obs_register_source(&info);
}

void Attach()
{
	if (!source) {
		OBSSourceAutoRelease created = obs_source_create_private(sourceId, "JC Stream Overlays", nullptr);
		source = created.Get();
	}
	obs_set_output_source(channel, source);
}

void Detach()
{
	if (source) {
		obs_set_output_source(channel, nullptr);
		source = nullptr;
	}
}

void Show(Layer layer, const QImage &horizontal, const QImage &vertical)
{
	Images images = {Prepare(horizontal), Prepare(vertical)};
	std::lock_guard lock(mutex);
	layers[(size_t)layer].next = std::move(images);
}

void Hide(Layer layer)
{
	std::lock_guard lock(mutex);
	layers[(size_t)layer].next.reset();
	layers[(size_t)layer].visible = false;
}

void RenderVertical(float width, float height)
{
	Render(1, width, height);
}

} // namespace JCStream::OverlayOutput
