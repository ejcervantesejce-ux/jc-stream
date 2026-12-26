#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace JCStream {

/** Position of a face, as a fraction of the width and height of the image. */
struct Face {
	float x;
	float y;
	float height;
};

/**
 * Finds the faces of an image in a thread of its own, because it takes longer
 * than a frame. It works on one image at a time.
 */
class FaceFinder {
	std::mutex mutex;
	std::condition_variable wake;
	std::vector<uint8_t> image;
	uint32_t width = 0;
	uint32_t height = 0;
	bool pending = false;
	bool stop = false;
	std::optional<std::vector<Face>> result;
	float seconds = 0.0f;

	std::thread thread;

	void Run();

public:
	FaceFinder();
	~FaceFinder();

	FaceFinder(const FaceFinder &) = delete;
	FaceFinder &operator=(const FaceFinder &) = delete;

	/** Copies the image, in BGRA. The previous one must be finished. */
	void Start(const uint8_t *data, uint32_t linesize, uint32_t width, uint32_t height);
	/** The faces of the last image, only once and when they are ready. */
	std::optional<std::vector<Face>> Take();
	/** What the last image took. */
	float Seconds();
};

} // namespace JCStream
