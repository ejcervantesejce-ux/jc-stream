#pragma once

#include <QColor>
#include <QFont>
#include <QImage>
#include <QString>

namespace JCStream {

/* What the ready-made scenes and the overlays share, so that they look like parts of the same set. */

QColor WithAlpha(QColor color, double alpha);
QColor Mix(const QColor &a, const QColor &b, double amount);
bool IsLight(const QColor &color);
/** The color of the text over a background. */
QColor InkOn(const QColor &background);

QFont TitleFont();
QFont DetailFont();

/** Reads a picture with the rotation of the camera. Null if it cannot be read. */
QImage ReadPicture(const QString &path, const QSize &maxSize);
/** A white logo cannot be seen on a light card, nor a black one on a dark card. Those take the color of the text. */
QImage WithContrast(const QImage &logo, bool lightBackground, const QColor &ink);

} // namespace JCStream
