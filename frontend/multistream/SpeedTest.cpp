#include "SpeedTest.hpp"

#include <util/base.h>
#include <util/curl/curl-helper.h>
#include <util/platform.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <random>

#include "moc_SpeedTest.cpp"

namespace JCStream {

namespace {

constexpr int connections = 4;
constexpr curl_off_t requestBytes = 10 * 1000 * 1000;
/* Lets every connection reach its speed and fill its buffers before measuring. */
constexpr int warmUpMs = 3000;
constexpr int windowMs = 6000;
/* Small enough for the bytes counted to be close to the bytes that really left. */
constexpr int sendBufferBytes = 256 * 1024;

struct Transfer {
	const std::atomic<bool> *stopping;
	std::atomic<uint64_t> *bytes;
	std::vector<char> noise;
	curl_off_t left = 0;
};

size_t ReadNoise(char *buffer, size_t size, size_t count, void *data)
{
	auto transfer = static_cast<Transfer *>(data);
	if (*transfer->stopping) {
		return CURL_READFUNC_ABORT;
	}

	const size_t length = (size_t)std::min<curl_off_t>(transfer->left,
							   (curl_off_t)std::min(size * count, transfer->noise.size()));
	memcpy(buffer, transfer->noise.data(), length);
	transfer->left -= (curl_off_t)length;
	*transfer->bytes += length;
	return length;
}

size_t IgnoreResponse(char *, size_t size, size_t count, void *)
{
	return size * count;
}

int CheckStopping(void *data, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
	return *static_cast<Transfer *>(data)->stopping ? 1 : 0;
}

int LimitSendBuffer(void *, curl_socket_t socket, curlsocktype)
{
	const int size = sendBufferBytes;
	setsockopt(socket, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char *>(&size), sizeof(size));
	return CURL_SOCKOPT_OK;
}

} // namespace

SpeedTest::SpeedTest(QObject *parent, std::string url_) : QObject(parent), url(std::move(url_))
{
	warmUp.setSingleShot(true);
	warmUp.setInterval(warmUpMs);
	connect(&warmUp, &QTimer::timeout, this, [this]() {
		windowStart = os_gettime_ns();
		windowBytes = bytes;
		window.start();
	});

	window.setSingleShot(true);
	window.setInterval(windowMs);
	connect(&window, &QTimer::timeout, this, [this]() {
		const double seconds = double(os_gettime_ns() - windowStart) / 1e9;
		/* If a connection failed, the total says nothing about the speed. */
		Finish(failed ? 0 : (int)(double(bytes - windowBytes) * 8.0 / 1000.0 / seconds));
	});
}

SpeedTest::~SpeedTest()
{
	Cancel();
}

void SpeedTest::Start()
{
	Cancel();
	stopping = false;
	failed = 0;
	bytes = 0;
	for (int i = 0; i < connections; i++) {
		threads.emplace_back(&SpeedTest::Upload, this);
	}
	warmUp.start();
}

void SpeedTest::Cancel()
{
	warmUp.stop();
	window.stop();
	stopping = true;
	for (std::thread &thread : threads) {
		thread.join();
	}
	threads.clear();
}

void SpeedTest::Finish(int kbps)
{
	Cancel();
	blog(LOG_INFO, "[rehearsal] Upload speed: %d kbps", kbps);
	emit Finished(kbps);
}

void SpeedTest::Upload()
{
	Transfer transfer{&stopping, &bytes};
	transfer.noise.resize(64 * 1024);
	std::mt19937 random(std::random_device{}());
	std::generate(transfer.noise.begin(), transfer.noise.end(), [&]() { return (char)random(); });

	std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
	if (!curl) {
		failed++;
		return;
	}

	/* Without "Expect", curl does not wait for an answer before sending. */
	std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers(
		curl_slist_append(curl_slist_append(nullptr, "Expect:"), "Content-Type: application/octet-stream"),
		curl_slist_free_all);

	curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
	curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers.get());
	curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE_LARGE, requestBytes);
	curl_easy_setopt(curl.get(), CURLOPT_READFUNCTION, ReadNoise);
	curl_easy_setopt(curl.get(), CURLOPT_READDATA, &transfer);
	curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, IgnoreResponse);
	curl_easy_setopt(curl.get(), CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl.get(), CURLOPT_XFERINFOFUNCTION, CheckStopping);
	curl_easy_setopt(curl.get(), CURLOPT_XFERINFODATA, &transfer);
	curl_easy_setopt(curl.get(), CURLOPT_SOCKOPTFUNCTION, LimitSendBuffer);
	curl_easy_setopt(curl.get(), CURLOPT_FAILONERROR, 1L);
	curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 5L);
	curl_obs_set_revoke_setting(curl.get());

	while (!stopping) {
		transfer.left = requestBytes;
		const CURLcode code = curl_easy_perform(curl.get());
		if (code != CURLE_OK && !stopping) {
			blog(LOG_WARNING, "[rehearsal] The speed test failed: %s", curl_easy_strerror(code));
			failed++;
			return;
		}
	}
}

} // namespace JCStream
