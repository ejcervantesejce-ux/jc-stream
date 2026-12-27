#pragma once

#include <QImage>

namespace JCStream {

/**
 * Draws the overlays over the finished program, so they do not belong to any
 * scene: they stay when the scene changes, also in studio mode.
 *
 * In the horizontal format they are a source in an output channel above the
 * scenes. The vertical canvas asks for its own version.
 */
namespace OverlayOutput {

/** From bottom to top. Each one shows an image. */
enum class Layer { Frame, Title };
constexpr int layerCount = 2;

/** Must be called once, before the first use. */
void RegisterTypes();

/** Puts the source above the scenes. Call it again after the scenes are unloaded. */
void Attach();
/** Must be called before the program closes. */
void Detach();

/** Fades to the image. If there was another one, it leaves first. */
void Show(Layer layer, const QImage &horizontal, const QImage &vertical);
void Hide(Layer layer);

/** Belongs to the graphics thread. */
void RenderVertical(float width, float height);

} // namespace OverlayOutput

} // namespace JCStream
