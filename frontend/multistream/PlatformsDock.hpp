#pragma once

#include <QString>
#include <QWidget>

#include <map>
#include <vector>

class QGridLayout;
class QPushButton;
class QScrollArea;

namespace JCStream {

class MultistreamEngine;
struct Destination;

/**
 * One button per platform, to enter its stream key and see if it is ready. It
 * works on the same destinations as the multistream dock.
 */
class PlatformsDock : public QWidget {
	Q_OBJECT

	enum class Mark { Off, Missing, Pending, Ready, Live, Error };

	struct Summary {
		/** Locale key. */
		const char *text;
		Mark mark;
	};

	struct Button {
		QPushButton *widget;
		/** Last one drawn. The status changes every second while streaming. */
		const char *text = nullptr;
	};

	MultistreamEngine *engine;
	std::map<QString, Button> buttons;

	QScrollArea *scroll;
	QGridLayout *grid;
	int columns = 0;

	std::vector<const Destination *> DestinationsOf(const QString &platform) const;
	Summary Describe(const Destination &destination) const;
	/** The one that needs the most attention, if the platform has several destinations. */
	Summary DescribeAll(const std::vector<const Destination *> &destinations) const;

	void Update();
	void Arrange();
	void Open(const QString &platform);
	void Edit(const Destination &destination);

protected:
	bool eventFilter(QObject *object, QEvent *event) override;

public:
	PlatformsDock(QWidget *parent, MultistreamEngine *engine);
};

} // namespace JCStream
