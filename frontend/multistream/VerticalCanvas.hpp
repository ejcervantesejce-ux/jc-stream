#pragma once

#include <obs.hpp>

namespace JCStream {

enum class Framing {
	/** Fills the frame with a part of the program that does not move. */
	Crop,
	/** Fills the frame and keeps a person in the center. */
	Follow,
	/** The whole program, with black bars. */
	Fit,
};

/**
 * 9:16 canvas that shows the program output, either cropped to fill the
 * frame, around a person or not, or whole with black bars. It follows scene changes and transitions
 * because it draws the finished program image. Scenes with lyrics are drawn
 * with the version of the lyrics made for this format (see VerticalTwins).
 */
class VerticalCanvas {
	OBSCanvasAutoRelease canvas;
	OBSSourceAutoRelease source;

	static bool GetVideoInfo(uint32_t width, uint32_t height, obs_video_info &ovi);

public:
	/** In the private settings of a scene that must always be shown whole. */
	static constexpr const char *wholeMark = "jcstream_vertical_whole";

	VerticalCanvas(uint32_t width, uint32_t height);
	~VerticalCanvas();

	VerticalCanvas(const VerticalCanvas &) = delete;
	VerticalCanvas &operator=(const VerticalCanvas &) = delete;

	/** Applies the size and the current frame rate. Fails while the canvas is being streamed. */
	bool Reset(uint32_t width, uint32_t height);
	/**
	 * @param position part of the program to keep when cropping: 0 is the left edge and 1 the right one. When
	 * following, it is what to show if there is nobody, and changing it chooses the closest person.
	 */
	void SetFraming(Framing framing, double position);
	/** Whether the person to follow is being seen right now. */
	bool SeesSubject() const;

	obs_canvas_t *Get() const { return canvas; }
	video_t *Video() const { return obs_canvas_get_video(canvas); }
};

} // namespace JCStream
