#pragma once

#include <QMenu>

class QActionGroup;

namespace JCStream {

class MultistreamEngine;

/**
 * Menu bar entry that shows and changes how late the whole stream goes out. It
 * is the stream delay of the profile, the same one as in the advanced settings.
 */
class DelayMenu : public QMenu {
	Q_OBJECT

	MultistreamEngine *engine;
	QActionGroup *choices;
	QAction *other;
	QAction *locked;

	void Update();
	void Choose(int seconds);
	void ChooseOther();

public:
	DelayMenu(QWidget *parent, MultistreamEngine *engine);

	/** Shows the current delay in the menu bar. */
	void UpdateTitle();
};

} // namespace JCStream
