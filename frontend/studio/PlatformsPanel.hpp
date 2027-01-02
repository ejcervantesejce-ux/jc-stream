#pragma once

#include <QWidget>

#include <map>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace JCStream {

class MultistreamEngine;
struct Destination;

/** The platforms with their status. A click opens the key. */
class PlatformsPanel : public QWidget {
	Q_OBJECT

	struct Row {
		QWidget *widget;
		QLabel *status;
	};

	MultistreamEngine *engine;
	QVBoxLayout *list;
	QPushButton *add;
	std::map<QString, Row> rows;

	void Rebuild();
	void Update();
	void ShowMenu(const QString &id, const QPoint &position);

protected:
	bool eventFilter(QObject *object, QEvent *event) override;

public:
	PlatformsPanel(QWidget *parent, MultistreamEngine *engine);

signals:
	/** Empty to choose the platform. */
	void EditRequested(const QString &platform, const QString &destination);
};

} // namespace JCStream
