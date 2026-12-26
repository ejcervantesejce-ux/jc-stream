#include "FaceFinder.hpp"

#include <util/platform.h>
#include <util/threading.h>

#include <facedetectcnn.h>

namespace JCStream {

namespace {

/* From 0 to 100. Below this there are too many things that are not a face. */
constexpr int minConfidence = 70;

std::vector<Face> Find(std::vector<uint8_t> &image, uint32_t width, uint32_t height)
{
	std::vector<uint8_t> buffer(FACEDETECTION_RESULT_BUFFER_SIZE);
	const int *count = facedetect_cnn(buffer.data(), image.data(), (int)width, (int)height, (int)width * 3);

	std::vector<Face> faces;
	if (!count) {
		return faces;
	}
	for (int i = 0; i < *count; i++) {
		/* Confidence, left, top, width, height and the eyes, nose and mouth. */
		auto face = reinterpret_cast<const short *>(count + 1) + i * FACEDETECTION_RESULT_STRIDE_SHORTS;
		if (face[0] < minConfidence) {
			continue;
		}
		faces.push_back({
			((float)face[1] + (float)face[3] * 0.5f) / (float)width,
			((float)face[2] + (float)face[4] * 0.5f) / (float)height,
			(float)face[4] / (float)height,
		});
	}
	return faces;
}

} // namespace

FaceFinder::FaceFinder() : thread(&FaceFinder::Run, this) {}

FaceFinder::~FaceFinder()
{
	{
		std::lock_guard lock(mutex);
		stop = true;
	}
	wake.notify_one();
	thread.join();
}

void FaceFinder::Run()
{
	os_set_thread_name("jcstream: faces");

	std::unique_lock lock(mutex);
	while (true) {
		wake.wait(lock, [this] { return stop || pending; });
		if (stop) {
			return;
		}
		pending = false;

		lock.unlock();
		const uint64_t start = os_gettime_ns();
		std::vector<Face> faces = Find(image, width, height);
		const float elapsed = (float)(os_gettime_ns() - start) / 1000000000.0f;
		lock.lock();

		result = std::move(faces);
		seconds = elapsed;
	}
}

void FaceFinder::Start(const uint8_t *data, uint32_t linesize, uint32_t newWidth, uint32_t newHeight)
{
	{
		std::lock_guard lock(mutex);
		width = newWidth;
		height = newHeight;
		image.resize((size_t)width * height * 3);
		uint8_t *out = image.data();
		for (uint32_t y = 0; y < height; y++) {
			const uint8_t *in = data + (size_t)linesize * y;
			for (uint32_t x = 0; x < width; x++, in += 4, out += 3) {
				out[0] = in[0];
				out[1] = in[1];
				out[2] = in[2];
			}
		}
		pending = true;
	}
	wake.notify_one();
}

std::optional<std::vector<Face>> FaceFinder::Take()
{
	std::lock_guard lock(mutex);
	std::optional<std::vector<Face>> taken;
	taken.swap(result);
	return taken;
}

float FaceFinder::Seconds()
{
	std::lock_guard lock(mutex);
	return seconds;
}

} // namespace JCStream
