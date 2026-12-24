#include "VerticalTwins.hpp"

#include <algorithm>
#include <iterator>
#include <mutex>
#include <utility>

namespace JCStream::VerticalTwins {

namespace {

constexpr const char *filterId = "jcstream_horizontal_only";

struct Entry {
	const void *owner;
	OBSWeakSource horizontal;
	OBSSource vertical;
	bool active = false;
};

std::mutex mutex;
std::vector<Entry> entries;

/* Only used by the graphics thread. */
bool hideHorizontal = false;

void AddFilter(obs_source_t *source)
{
	bool found = false;
	auto find = [](obs_source_t *, obs_source_t *filter, void *data) {
		if (strcmp(obs_source_get_id(filter), filterId) == 0) {
			*static_cast<bool *>(data) = true;
		}
	};
	obs_source_enum_filters(source, find, &found);

	if (!found) {
		OBSSourceAutoRelease filter =
			obs_source_create_private(filterId, obs_source_get_display_name(filterId), nullptr);
		obs_source_filter_add(source, filter);
	}
}

/** Visible sources of the scene that have a twin, from bottom to top. */
std::vector<OBSSource> FindTwins(obs_source_t *source)
{
	std::vector<OBSSource> found;

	obs_scene_t *scene = obs_scene_from_source(source);
	if (!scene) {
		return found;
	}

	std::vector<OBSSource> visible;
	auto collect = [](obs_scene_t *, obs_sceneitem_t *item, void *data) {
		if (obs_sceneitem_visible(item)) {
			static_cast<std::vector<OBSSource> *>(data)->emplace_back(obs_sceneitem_get_source(item));
		}
		return true;
	};
	obs_scene_enum_items(scene, collect, &visible);

	std::lock_guard lock(mutex);
	for (const OBSSource &item : visible) {
		for (const Entry &entry : entries) {
			if (obs_weak_source_references_source(entry.horizontal, item)) {
				found.push_back(entry.vertical);
			}
		}
	}
	return found;
}

} // namespace

void RegisterTypes()
{
	obs_source_info info = {};
	info.id = filterId;
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_SRGB | OBS_SOURCE_CAP_DISABLED;
	info.get_name = [](void *) {
		return "JC Stream 16:9";
	};
	info.create = [](obs_data_t *, obs_source_t *source) -> void * {
		return source;
	};
	info.destroy = [](void *) {
	};
	info.video_render = [](void *data, gs_effect_t *) {
		if (!hideHorizontal) {
			obs_source_skip_video_filter(static_cast<obs_source_t *>(data));
		}
	};
	obs_register_source(&info);
}

void Set(const void *owner, const std::vector<Twin> &twins)
{
	std::vector<Entry> added;
	for (const Twin &twin : twins) {
		AddFilter(twin.horizontal);
		added.push_back({owner, OBSGetWeakRef(twin.horizontal), twin.vertical});
	}

	std::vector<Entry> removed;
	{
		std::lock_guard lock(mutex);
		const auto first = std::stable_partition(entries.begin(), entries.end(), [owner](const Entry &entry) {
			return entry.owner != owner;
		});
		removed.assign(std::make_move_iterator(first), std::make_move_iterator(entries.end()));
		entries.erase(first, entries.end());
		std::move(added.begin(), added.end(), std::back_inserter(entries));
	}

	/* Outside of the lock, because it can destroy the sources. */
	for (const Entry &entry : removed) {
		if (entry.active) {
			obs_source_dec_active(entry.vertical);
		}
	}
}

void Clear(const void *owner)
{
	Set(owner, {});
}

void Tick()
{
	std::lock_guard lock(mutex);
	for (Entry &entry : entries) {
		OBSSource horizontal = OBSGetStrongRef(entry.horizontal);
		const bool active = horizontal && obs_source_active(horizontal);
		if (active == entry.active) {
			continue;
		}
		entry.active = active;
		if (active) {
			obs_source_inc_active(entry.vertical);
		} else {
			obs_source_dec_active(entry.vertical);
		}
	}
}

bool SceneHasTwins(obs_source_t *scene)
{
	return !FindTwins(scene).empty();
}

void RenderWithoutHorizontal(obs_source_t *scene)
{
	hideHorizontal = true;
	obs_source_video_render(scene);
	hideHorizontal = false;
}

void RenderVertical(obs_source_t *scene, float width, float height)
{
	for (const OBSSource &twin : FindTwins(scene)) {
		const uint32_t twinWidth = obs_source_get_width(twin);
		const uint32_t twinHeight = obs_source_get_height(twin);
		if (!twinWidth || !twinHeight) {
			continue;
		}
		gs_matrix_push();
		gs_matrix_scale3f(width / (float)twinWidth, height / (float)twinHeight, 1.0f);
		obs_source_video_render(twin);
		gs_matrix_pop();
	}
}

} // namespace JCStream::VerticalTwins
