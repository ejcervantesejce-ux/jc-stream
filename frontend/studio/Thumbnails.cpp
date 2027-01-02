#include "Thumbnails.hpp"

#include <utility/ScreenshotObj.hpp>

#include <obs.hpp>

#include <QDateTime>

#include <memory>

#include "moc_Thumbnails.cpp"

namespace JCStream {

namespace {

constexpr QSize pictureSize(320, 180);
constexpr int interval = 250;
/** How old a picture has to be to draw it again. */
constexpr qint64 refresh = 2000;
/** Nobody is looking at a picture that has not been painted after it changed. */
constexpr qint64 forgotten = 6000;

std::unique_ptr<Thumbnails> instance;

} // namespace

Thumbnails::Thumbnails()
{
	connect(&timer, &QTimer::timeout, this, &Thumbnails::DrawNext);
	timer.start(interval);
}

Thumbnails &Thumbnails::Get()
{
	if (!instance) {
		instance.reset(new Thumbnails);
	}
	return *instance;
}

void Thumbnails::Close()
{
	instance.reset();
}

QPixmap Thumbnails::Picture(const QString &scene)
{
	Entry &entry = entries[scene];
	entry.asked = QDateTime::currentMSecsSinceEpoch();
	return entry.picture;
}

void Thumbnails::DrawNext()
{
	if (current) {
		return;
	}

	const qint64 now = QDateTime::currentMSecsSinceEpoch();
	auto oldest = entries.end();
	for (auto it = entries.begin(); it != entries.end(); ++it) {
		if (now - it->second.asked < forgotten && now - it->second.drawn > refresh &&
		    (oldest == entries.end() || it->second.drawn < oldest->second.drawn)) {
			oldest = it;
		}
	}
	if (oldest == entries.end()) {
		return;
	}

	const QString scene = oldest->first;
	oldest->second.drawn = now;
	OBSSourceAutoRelease source = obs_get_source_by_uuid(scene.toUtf8().constData());
	if (!source) {
		entries.erase(oldest);
		return;
	}

	ScreenshotObj::Options options;
	options.size = pictureSize;
	options.outputToFile = false;
	current = new ScreenshotObj(source, options);
	connect(current, &ScreenshotObj::imageReady, this, [this, scene](const QImage &image) {
		const auto it = entries.find(scene);
		if (it != entries.end() && !image.isNull()) {
			it->second.picture = QPixmap::fromImage(image);
			emit Changed(scene);
		}
	});
}

} // namespace JCStream
