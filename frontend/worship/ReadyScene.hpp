#pragma once

#include <QColor>
#include <QImage>
#include <QString>

#include <vector>

namespace JCStream {

/** A full-screen card with a title, that anyone can fill in without editing sources. */
struct ReadyScene {
	enum class LogoPlace { Center, TopLeft, TopRight, BottomLeft, BottomRight };

	/** Id of the design it comes from. */
	QString design;
	QString title;
	QString detail;
	QColor background;
	QColor ornament;
	/** Paths of the pictures, or empty. */
	QString picture;
	QString logo;
	LogoPlace logoPlace = LogoPlace::Center;
	/** Percentage of the normal size. */
	int logoSize = 100;
};

struct ReadySceneDesign {
	const char *id;
	/** Keys of the locale. */
	const char *name;
	const char *title;
	const char *detail;
	const char *background;
	const char *ornament;
	/** Only for some dates of the year. */
	bool seasonal;
};

const std::vector<ReadySceneDesign> &ReadySceneDesigns();
const ReadySceneDesign *FindReadySceneDesign(const QString &id);

/** Reads a picture with the rotation of the camera. Null if it cannot be read. */
QImage ReadPicture(const QString &path, const QSize &maxSize);

/** Draws the card. It is the vertical version if the size is taller than wide. */
QImage DrawReadyScene(const ReadyScene &scene, const QSize &size);

} // namespace JCStream
