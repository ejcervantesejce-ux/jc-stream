#include "RehearsalBanner.hpp"
#include "Rehearsal.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

#include "moc_RehearsalBanner.cpp"

namespace JCStream {

RehearsalBanner::RehearsalBanner(QWidget *parent, Rehearsal &rehearsal_) : QFrame(parent), rehearsal(rehearsal_)
{
	/* Amber, so that it is never taken for the red of a live broadcast. */
	setObjectName("rehearsalBanner");
	setStyleSheet("#rehearsalBanner { background: #f5b301; }"
		      "#rehearsalBanner QLabel { color: #1a1a1a; font-weight: bold; }");

	text = new QLabel(this);
	text->setWordWrap(true);

	stop = new QPushButton(QTStr("JCStream.Rehearsal.Banner.Stop"), this);
	connect(stop, &QPushButton::clicked, this, [this]() { rehearsal.Stop(); });

	auto layout = new QHBoxLayout(this);
	layout->setContentsMargins(12, 6, 6, 6);
	layout->addWidget(text, 1);
	layout->addWidget(stop);

	connect(&rehearsal, &Rehearsal::Changed, this, &RehearsalBanner::Update);
	Update();
}

void RehearsalBanner::Update()
{
	const int seconds = rehearsal.Seconds();
	const QString time =
		QStringLiteral("%1:%2").arg(seconds / 60, 2, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0'));
	text->setText(rehearsal.IsStopping() ? QTStr("JCStream.Rehearsal.Finishing")
					     : QTStr("JCStream.Rehearsal.Banner").arg(time));
	stop->setEnabled(!rehearsal.IsStopping());
	setVisible(rehearsal.IsRunning());
}

} // namespace JCStream
