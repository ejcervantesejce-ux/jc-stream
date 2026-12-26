#pragma once

#include <QObject>
#include <QTimer>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace JCStream {

/**
 * Measures the upload speed by sending random bytes, never the video, to the
 * public speed test of Cloudflare. Uses several connections at once, as a
 * broadcast to several platforms does.
 */
class SpeedTest : public QObject {
	Q_OBJECT

	std::string url;
	std::vector<std::thread> threads;
	std::atomic<bool> stopping = false;
	std::atomic<int> failed = 0;
	std::atomic<uint64_t> bytes = 0;

	QTimer warmUp;
	QTimer window;
	uint64_t windowStart = 0;
	uint64_t windowBytes = 0;

	void Upload();
	void Finish(int kbps);

public:
	static constexpr const char *defaultUrl = "https://speed.cloudflare.com/__up";

	explicit SpeedTest(QObject *parent = nullptr, std::string url = defaultUrl);
	~SpeedTest();

	void Start();
	/** Does not emit Finished. */
	void Cancel();

signals:
	/** @param kbps 0 if the speed could not be measured. */
	void Finished(int kbps);
};

} // namespace JCStream
