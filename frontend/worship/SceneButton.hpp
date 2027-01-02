#pragma once

#include <QWidget>

class QMenu;
class QPushButton;

namespace JCStream {
class Card;
}

namespace JCStream {

/** A button that puts a scene or an overlay on air, with a small menu to change it. */
class SceneButton : public QWidget {
	Q_OBJECT

public:
	/** The cards are for the wide panels of the studio. */
	enum class Style { Button, SceneCard, OverlayCard };

private:
	/** One of the two, depending on the style. */
	QPushButton *button = nullptr;
	Card *card = nullptr;
	QMenu *menu;

public:
	explicit SceneButton(QWidget *parent, Style style = Style::Button);

	void SetText(const QString &text);
	void SetHelp(const QString &text);
	void SetOnAir(bool onAir);
	/** The ones below only show in the cards. */
	void SetScene(const QString &uuid);
	void SetDetail(const QString &text);
	void SetKey(int key);
	QMenu *Menu() const { return menu; }

	/** Asks for the text of a button. Returns false if the person cancels. */
	static bool AskLabel(QWidget *parent, QString &label);

signals:
	void Clicked();
};

} // namespace JCStream
