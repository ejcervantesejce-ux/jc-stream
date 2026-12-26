#pragma once

#include <QFrame>

class QLabel;
class QPushButton;

namespace JCStream {

class Rehearsal;

/** Strip over the preview that makes clear that this is a rehearsal and nobody is watching. */
class RehearsalBanner : public QFrame {
	Q_OBJECT

	Rehearsal &rehearsal;
	QLabel *text;
	QPushButton *stop;

	void Update();

public:
	RehearsalBanner(QWidget *parent, Rehearsal &rehearsal);
};

} // namespace JCStream
