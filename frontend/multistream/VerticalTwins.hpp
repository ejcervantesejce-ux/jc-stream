#pragma once

#include <obs.hpp>

#include <vector>

namespace JCStream {

/**
 * Some sources, such as the lyrics, are laid out for 16:9 and would lose their
 * sides when the program is cropped to 9:16. Each of them can have a twin laid
 * out for 9:16, which takes its place on the vertical canvas.
 */
namespace VerticalTwins {

struct Twin {
	/** Source that is in the scenes. */
	OBSSource horizontal;
	/** Source that covers the whole vertical canvas instead. */
	OBSSource vertical;
};

/** Must be called before loading the scenes, because they save the filter that hides the horizontal source. */
void RegisterTypes();

/** Replaces the twins of the owner. Call it from the UI thread. */
void Set(const void *owner, const std::vector<Twin> &twins);
/** Each owner must call it before the scenes are unloaded. */
void Clear(const void *owner);

/** The following functions belong to the graphics thread. */

/** Keeps each twin running only while its horizontal source is on the program. */
void Tick();
bool SceneHasTwins(obs_source_t *scene);
/** Draws the scene without the horizontal sources that have a twin. */
void RenderWithoutHorizontal(obs_source_t *scene);
/** Draws the twins of the sources that are visible in the scene. */
void RenderVertical(obs_source_t *scene, float width, float height);

} // namespace VerticalTwins

} // namespace JCStream
