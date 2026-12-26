#pragma once

#include <QWidget>

class QMenu;
class QPushButton;

namespace JCStream {

/** A button that puts a scene on air, with a small menu to change it. */
class SceneButton : public QWidget {
	Q_OBJECT

	QPushButton *button;
	QMenu *menu;

public:
	explicit SceneButton(QWidget *parent);

	void SetText(const QString &text);
	void SetHelp(const QString &text);
	void SetOnAir(bool onAir);
	QMenu *Menu() const { return menu; }

	/** Asks for the text of a button. Returns false if the person cancels. */
	static bool AskLabel(QWidget *parent, QString &label);

signals:
	void Clicked();
};

} // namespace JCStream
