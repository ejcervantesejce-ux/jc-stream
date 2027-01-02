#pragma once

#include <QObject>
#include <QPixmap>
#include <QPointer>
#include <QTimer>

#include <map>

class ScreenshotObj;

namespace JCStream {

/** Small pictures of the scenes. Draws one scene at a time, and only those that somebody is looking at. */
class Thumbnails : public QObject {
	Q_OBJECT

	struct Entry {
		QPixmap picture;
		qint64 drawn = 0;
		qint64 asked = 0;
	};

	std::map<QString, Entry> entries;
	QPointer<ScreenshotObj> current;
	QTimer timer;

	Thumbnails();
	void DrawNext();

public:
	static Thumbnails &Get();
	/** Has to be called before the scenes are destroyed. */
	static void Close();

	/** The last picture of the scene, or null. Call it from the paint event. */
	QPixmap Picture(const QString &scene);

signals:
	void Changed(const QString &scene);
};

} // namespace JCStream
