#pragma once

#include <QWidget>

#include <map>

class QVBoxLayout;

namespace JCStream {

class Card;

/** All the scenes, with the one in the preview and the one on air. Only for the complete mode. */
class ScenesPanel : public QWidget {
	Q_OBJECT

	QVBoxLayout *list;
	std::map<QString, Card *> cards;

public:
	explicit ScenesPanel(QWidget *parent);

	void Rebuild();
	void UpdateCurrent();

signals:
	void AddRequested();
	void MenuRequested(const QString &name);
};

} // namespace JCStream
