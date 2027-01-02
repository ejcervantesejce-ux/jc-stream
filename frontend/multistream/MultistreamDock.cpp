#include "MultistreamDock.hpp"
#include "DestinationDialog.hpp"
#include "MultistreamEngine.hpp"
#include "QualityDialog.hpp"
#include "Rehearsal.hpp"
#include "RehearsalDialog.hpp"

#include <studio/Look.hpp>

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <vector>

#include "moc_MultistreamDock.cpp"

namespace JCStream {

namespace {

QString FormatTime(int seconds)
{
	return QStringLiteral("%1:%2:%3")
		.arg(seconds / 3600)
		.arg(seconds / 60 % 60, 2, 10, QChar('0'))
		.arg(seconds % 60, 2, 10, QChar('0'));
}

struct StatusText {
	QString text;
	const char *color;
};

/* The colors are readable on both the dark and the light themes. */
StatusText Describe(const Status &status, const Destination &destination)
{
	switch (status.state) {
	case State::Connecting:
		if (status.remaining > 0) {
			return {QTStr("JCStream.State.Delayed").arg(FormatTime(status.remaining)), "#d08700"};
		}
		return {QTStr("JCStream.State.Connecting"), "#d08700"};
	case State::Live: {
		QString text = QTStr("JCStream.State.Live").arg(FormatTime(status.seconds)).arg(status.kbps);
		if (status.droppedPercent >= 0.1) {
			text += " · " + QTStr("JCStream.State.Dropped").arg(status.droppedPercent, 0, 'f', 1);
		}
		return {text, "#1f9d55"};
	}
	case State::Reconnecting:
		return {QTStr("JCStream.State.Reconnecting"), "#d08700"};
	case State::Stopping:
		if (status.remaining > 0) {
			return {QTStr("JCStream.State.Finishing").arg(FormatTime(status.remaining)), "#d08700"};
		}
		return {QTStr("JCStream.State.Stopping"), "#d08700"};
	case State::Error:
		return {status.error.section('\n', 0, 0), "#e5484d"};
	case State::Idle:
		break;
	}
	if (!destination.IsComplete()) {
		return {QTStr("JCStream.State.NeedsKey"), nullptr};
	}
	return {QTStr(destination.NeedsNewKey() ? "JCStream.State.NeedsNewKey" : "JCStream.State.Ready"), nullptr};
}

QToolButton *AddButton(QWidget *parent, const char *iconClass, const QString &text)
{
	auto button = new QToolButton(parent);
	button->setProperty("class", iconClass);
	button->setToolTip(text);
	button->setAccessibleName(text);
	return button;
}

} // namespace

MultistreamDock::MultistreamDock(QWidget *parent, MultistreamEngine *engine_) : QWidget(parent), engine(engine_)
{
	empty = new QLabel(QTStr("JCStream.Multistream.Empty"), this);
	empty->setWordWrap(true);
	empty->setAlignment(Qt::AlignCenter);

	auto content = new QWidget(this);
	list = new QVBoxLayout(content);
	list->setContentsMargins(0, 0, 0, 0);
	list->addWidget(empty);
	list->addStretch();

	auto scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);

	add = new QPushButton(QTStr("JCStream.Destination.Add"), this);
	connect(add, &QPushButton::clicked, this, &MultistreamDock::Add);

	quality = new QPushButton(QTStr("JCStream.Quality"), this);
	connect(quality, &QPushButton::clicked, this, &MultistreamDock::EditQuality);

	rehearse = new QPushButton(this);
	rehearse->setToolTip(QTStr("JCStream.Rehearsal.Help"));
	connect(rehearse, &QPushButton::clicked, this, &MultistreamDock::StartOrStopRehearsal);

	startAll = new QPushButton(this);
	startAll->setMinimumHeight(36);
	connect(startAll, &QPushButton::clicked, this, [this]() { StartOrStopAll(); });

	auto buttons = new QHBoxLayout;
	buttons->addWidget(add);
	buttons->addWidget(quality);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	layout->addWidget(scroll, 1);
	layout->addLayout(buttons);
	layout->addWidget(rehearse);
	layout->addWidget(startAll);

	connect(engine, &MultistreamEngine::DestinationsChanged, this, &MultistreamDock::RebuildList);
	connect(engine, &MultistreamEngine::StatusChanged, this, &MultistreamDock::UpdateStatus);

	/* Queued, so that the rehearsal is over before the dialog opens. */
	connect(&engine->GetRehearsal(), &Rehearsal::Finished, this, &MultistreamDock::ShowReport,
		Qt::QueuedConnection);

	RebuildList();
}

void MultistreamDock::RebuildList()
{
	for (auto &[id, row] : rows) {
		list->removeWidget(row.widget);
		row.widget->hide();
		/* The change may come from one of the buttons of the row. */
		row.widget->deleteLater();
	}
	rows.clear();

	int index = 0;
	for (const Destination &destination : engine->Destinations()) {
		const QString id = destination.id;
		Row row;

		row.widget = new QWidget(this);

		row.enabled = new QCheckBox(destination.name, row.widget);
		row.enabled->setChecked(destination.enabled);
		row.enabled->setToolTip(QTStr("JCStream.Destination.Enabled"));
		connect(row.enabled, &QCheckBox::toggled, this,
			[this, id](bool enabled) { engine->SetEnabled(id, enabled); });

		auto format = new QLabel(destination.vertical ? "9:16" : "16:9", row.widget);
		format->setToolTip(QTStr(destination.vertical ? "JCStream.Format.Vertical"
							      : "JCStream.Format.Horizontal"));

		row.status = new QLabel(row.widget);
		row.status->setWordWrap(true);

		row.toggle = AddButton(row.widget, "icon-media-play", QString());
		connect(row.toggle, &QToolButton::clicked, this, [this, id]() {
			if (engine->IsActive(id)) {
				engine->Stop(id);
			} else {
				StartOne(id);
			}
		});

		row.edit = AddButton(row.widget, "icon-gear", QTStr("JCStream.Destination.Edit"));
		connect(row.edit, &QToolButton::clicked, this, [this, id]() { Edit(id); });

		row.remove = AddButton(row.widget, "icon-trash", QTStr("JCStream.Destination.Remove"));
		connect(row.remove, &QToolButton::clicked, this, [this, id]() { Remove(id); });

		auto grid = new QGridLayout(row.widget);
		grid->setContentsMargins(0, 4, 0, 4);
		grid->setColumnStretch(0, 1);
		grid->addWidget(row.enabled, 0, 0);
		grid->addWidget(format, 0, 1);
		grid->addWidget(row.toggle, 0, 2);
		grid->addWidget(row.edit, 0, 3);
		grid->addWidget(row.remove, 0, 4);
		grid->addWidget(row.status, 1, 0, 1, 5);

		list->insertWidget(index++, row.widget);
		rows.emplace(id, row);
	}

	empty->setVisible(rows.empty());
	UpdateStatus();
}

void MultistreamDock::UpdateStatus()
{
	const bool rehearsing = engine->IsRehearsing();
	bool anyEnabled = false;

	for (const Destination &destination : engine->Destinations()) {
		auto it = rows.find(destination.id);
		if (it == rows.end()) {
			continue;
		}

		Row &row = it->second;
		const Status status = engine->GetStatus(destination.id);
		const bool active = engine->IsActive(destination.id);
		const StatusText description = rehearsing ? StatusText{QTStr("JCStream.State.Rehearsing"), "#d08700"}
							  : Describe(status, destination);
		anyEnabled |= destination.enabled;

		row.status->setText(description.text);
		row.status->setToolTip(status.error);
		const QString style = description.color ? QStringLiteral("color: %1").arg(description.color) : QString();
		if (row.status->styleSheet() != style) {
			row.status->setStyleSheet(style);
		}

		const char *iconClass = active ? "icon-media-stop" : "icon-media-play";
		if (row.toggle->property("class").toString() != iconClass) {
			setClasses(row.toggle, iconClass);
		}
		const QString action = QTStr(active ? "JCStream.Destination.Stop" : "JCStream.Destination.Start");
		row.toggle->setToolTip(action);
		row.toggle->setAccessibleName(action);
		row.toggle->setEnabled(status.state != State::Stopping && !rehearsing);
		row.enabled->setEnabled(!rehearsing);
		row.edit->setEnabled(!active && !rehearsing);
		row.remove->setEnabled(!active && !rehearsing);
	}

	const bool active = engine->IsActive();
	const char *action = "JCStream.Multistream.StartAll";
	if (engine->IsFinishing()) {
		action = "JCStream.Multistream.CutAll";
	} else if (active) {
		action = "JCStream.Multistream.StopAll";
	}
	startAll->setText(QTStr(action));
	startAll->setEnabled((active || anyEnabled) && !rehearsing);
	quality->setEnabled(!active && !rehearsing);
	add->setEnabled(!rehearsing);
	rehearse->setText(QTStr(rehearsing ? "JCStream.Rehearsal.Stop" : "JCStream.Rehearsal.Start"));
	rehearse->setEnabled(!active && !engine->GetRehearsal().IsStopping());
}

void MultistreamDock::Add()
{
	DestinationDialog dialog(this, Destination());
	if (dialog.exec() == QDialog::Accepted) {
		engine->SetDestination(dialog.GetDestination());
	}
}

void MultistreamDock::Edit(const QString &id)
{
	const Destination *destination = engine->Find(id);
	if (!destination) {
		return;
	}

	DestinationDialog dialog(this, *destination);
	if (dialog.exec() == QDialog::Accepted) {
		engine->SetDestination(dialog.GetDestination());
	}
}

void MultistreamDock::Remove(const QString &id)
{
	const Destination *destination = engine->Find(id);
	if (!destination) {
		return;
	}

	const auto answer = OBSMessageBox::question(this, QTStr("JCStream.Destination.Remove"),
						    QTStr("JCStream.Destination.RemoveQuestion").arg(destination->name));
	if (answer == QMessageBox::Yes) {
		engine->RemoveDestination(id);
	}
}

void MultistreamDock::EditQuality()
{
	QualityDialog dialog(this, engine->GetQuality());
	if (dialog.exec() == QDialog::Accepted) {
		engine->SetQuality(dialog.GetQuality());
	}
}

void MultistreamDock::StartOne(const QString &id)
{
	const Destination *destination = engine->Find(id);
	if (!destination) {
		return;
	}

	if (destination->NeedsNewKey()) {
		DestinationDialog dialog(this, *destination, true);
		if (dialog.exec() != QDialog::Accepted) {
			return;
		}
		engine->SetDestination(dialog.GetDestination());
	}

	engine->Start(id);
}

void MultistreamDock::StartOrStopAll(bool askForKeys)
{
	if (engine->IsFinishing()) {
		const auto answer = OBSMessageBox::question(this, QTStr("JCStream.Multistream.CutAll"),
							    QTStr("JCStream.Multistream.CutQuestion"));
		/* It may have finished while the question was open. */
		if (answer == QMessageBox::Yes && engine->IsFinishing()) {
			engine->CutAll();
		}
		return;
	}
	if (engine->IsActive()) {
		engine->StopAll();
		return;
	}

	/* The list can change while the dialogs that ask for a key are open. */
	std::vector<QString> ready;
	std::vector<QString> needKey;
	for (const Destination &destination : engine->Destinations()) {
		if (destination.enabled) {
			(destination.NeedsNewKey() ? needKey : ready).push_back(destination.id);
		}
	}
	if (!askForKeys) {
		needKey.clear();
	}

	/* Asks for every key first, so that all the destinations start together. */
	for (const QString &id : needKey) {
		const Destination *destination = engine->Find(id);
		if (!destination) {
			continue;
		}
		DestinationDialog dialog(this, *destination, true);
		if (dialog.exec() == QDialog::Accepted) {
			engine->SetDestination(dialog.GetDestination());
			ready.push_back(id);
		}
	}

	for (const QString &id : ready) {
		engine->Start(id);
	}
}

void MultistreamDock::StartOrStopRehearsal()
{
	Rehearsal &rehearsal = engine->GetRehearsal();
	if (rehearsal.IsRunning()) {
		rehearsal.Stop();
		return;
	}

	const QString error = rehearsal.Start();
	if (!error.isEmpty()) {
		OBSMessageBox::warning(this, QTStr("JCStream.Rehearsal"), error);
	}
}

void MultistreamDock::UseInStudio()
{
	rehearse->hide();
	startAll->hide();

	auto header = new QHBoxLayout;
	header->addWidget(Look::Label(this, "title", QTStr("JCStream.Platforms")));
	header->addStretch();
	for (QPushButton *button : {quality, add}) {
		Look::SetKind(button, "small");
		header->addWidget(button);
	}
	auto outer = static_cast<QVBoxLayout *>(layout());
	outer->setContentsMargins(0, 0, 0, 0);
	outer->insertLayout(0, header);
}

void MultistreamDock::ShowReport()
{
	RehearsalDialog dialog(this, engine);
	dialog.exec();
	if (dialog.RehearseAgain() && !engine->IsRehearsing()) {
		StartOrStopRehearsal();
	}
}

} // namespace JCStream
