#pragma once

#include <QColor>
#include <QIcon>
#include <QSize>
#include <QString>

class QAbstractButton;
class QFrame;
class QLabel;
class QPushButton;
class QWidget;

namespace JCStream::Look {

/* The palette of studio.qss, for what is painted by hand. */
inline const QColor window("#15120d");
inline const QColor panel("#1f1b15");
inline const QColor raised("#2a251d");
inline const QColor line("#39332a");
inline const QColor text("#f3ede1");
inline const QColor muted("#b0a796");
inline const QColor gold("#d6b26a");
inline const QColor goldDark("#3a301d");
inline const QColor onGold("#1a150b");
/** Only for what is on air. */
inline const QColor air("#e02b2b");
inline const QColor airDark("#3b1413");
inline const QColor good("#6fbf73");
inline const QColor warning("#f0a94b");

/** Styles a window of the new interface. */
void Apply(QWidget *widget);

/** One of the line icons of studio/icons. */
QPixmap Pixmap(const QString &name, const QColor &color, int size, qreal ratio);
/** Takes the second color while the button is checked. */
QIcon Icon(const QString &name, const QColor &color = text, const QColor &checked = QColor());
/** With the icon to the left of a text, which leaves some space between them. Meant for iconWithText. */
QIcon TextIcon(const QString &name, const QColor &color = text, const QColor &checked = QColor());
inline constexpr QSize iconWithText(21, 16);

/** The logo of a platform on its color. */
QPixmap PlatformLogo(const QString &platform, int size, qreal ratio);

/** Changes the look of a widget, see studio.qss. */
void SetKind(QWidget *widget, const char *kind);

QPushButton *Button(QWidget *parent, const char *kind, const QString &text, const QString &icon = QString());
/** Only an icon, so the text becomes the tooltip. */
QPushButton *IconButton(QWidget *parent, const QString &icon, const QString &text);
QLabel *Label(QWidget *parent, const char *kind, const QString &text = QString());
QFrame *Panel(QWidget *parent);

} // namespace JCStream::Look
