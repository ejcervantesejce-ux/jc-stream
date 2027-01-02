#pragma once

#include "Review.hpp"

#include <multistream/SpeedTest.hpp>

#include <QDialog>
#include <QTimer>

#include <functional>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace JCStream {

/** The list to check before going on air, with a button for what is missing. */
class ReviewDialog : public QDialog {
	Q_OBJECT

public:
	enum Result { Cancelled, Stream, Rehearse, Fixing };

private:
	std::function<std::vector<ReviewItem>()> check;
	int needed;
	std::vector<ReviewItem> shown;
	QVBoxLayout *list;
	QTimer timer;
	SpeedTest speedTest;
	QWidget *internet = nullptr;
	QPushButton *stream;
	ReviewItem chosen;
	bool measured = false;
	int kbps = 0;

	QWidget *AddRow(const QString &icon, const QColor &color, const ReviewItem &item);
	void Update();
	void UpdateInternet();

public:
	/** @param check looks at everything again, because it can be fixed while this is open */
	ReviewDialog(QWidget *parent, std::function<std::vector<ReviewItem>()> check, int neededKbps, bool live);

	/** What the person wants to fix, if the result is Fixing. */
	const ReviewItem &Chosen() const { return chosen; }
};

} // namespace JCStream
