#pragma once

#include <QColor>
#include <QImage>
#include <QString>

#include <vector>

namespace JCStream {

/** Something that is shown over the picture: a name, a notice or a frame. */
struct Overlay {
	enum class Shape {
		/** In a corner, for the name of a person or the topic. It can have a photo. */
		Name,
		/** From side to side, with the text in the center. */
		Banner,
		/** Around the whole picture. It stays while the others come and go. */
		Frame,
	};

	QString id;
	/** Text of the button. */
	QString label;
	Shape shape = Shape::Name;
	QString title;
	QString detail;
	/** Path of the photo, or empty. Only for the names. */
	QString photo;
	bool top = false;
	/** 0 if it stays until someone takes it off. */
	int seconds = 10;
};

/** The look that all the overlays share. */
struct OverlayStyle {
	/** Id of the kit. */
	QString kit = "classic";
	QColor background;
	QColor ornament;
	QString logo;
};

struct OverlayKit {
	const char *id;
	/** Key of the locale. */
	const char *name;
	const char *background;
	const char *ornament;
};

/** The overlays that the panel starts with. */
struct OverlayTemplate {
	/** Keys of the locale. The title is empty if the person has to write it. */
	const char *label;
	const char *title;
	const char *detail;
	Overlay::Shape shape;
	int seconds;
};

const std::vector<OverlayKit> &OverlayKits();
const std::vector<OverlayTemplate> &OverlayTemplates();

/** Draws it with a transparent background. It is the vertical version if the size is taller than wide. */
QImage DrawOverlay(const Overlay &overlay, const OverlayStyle &style, const QSize &size);

} // namespace JCStream
