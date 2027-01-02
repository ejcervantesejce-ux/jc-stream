#include "PlatformsPanel.hpp"
#include "Look.hpp"

#include <multistream/MultistreamEngine.hpp>

#include <OBSApp.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <cstring>

#include "moc_PlatformsPanel.cpp"

namespace JCStream {

namespace {

/** They have a row even without a key. */
constexpr const char *mainPlatforms[] = {"facebook", "instagram", "tiktok", "youtube"};

struct Text {
	const char *text;
	const char *kind;
};

Text Describe(const Destination &destination, const Status &status)
{
	switch (status.state) {
	case State::Connecting:
		return {status.remaining > 0 ? "JCStream.Platforms.Delayed" : "JCStream.Platforms.Connecting", "warn"};
	case State::Reconnecting:
		return {"JCStream.Studio.Platform.Reconnecting", "warn"};
	case State::Live:
		if (status.droppedPercent >= 2.0) {
			return {"JCStream.Studio.Platform.Slow", "warn"};
		}
		return {"JCStream.Studio.Platform.Live", "good"};
	case State::Stopping:
		return {"JCStream.State.Stopping", "muted"};
	case State::Error:
		return {"JCStream.Platforms.Error", "bad"};
	case State::Idle:
		break;
	}
	if (!destination.enabled) {
		return {"JCStream.Platforms.Off", "muted"};
	}
	if (!destination.IsComplete()) {
		return {"JCStream.Platforms.NeedsKey", "warn"};
	}
	if (destination.NeedsNewKey()) {
		return {"JCStream.Studio.Platform.NewKey", "warn"};
	}
	return {"JCStream.Platforms.Ready", "good"};
}

} // namespace

PlatformsPanel::PlatformsPanel(QWidget *parent, MultistreamEngine *engine_) : QWidget(parent), engine(engine_)
{
	add = Look::IconButton(this, "plus", QTStr("JCStream.Destination.Add"));
	connect(add, &QPushButton::clicked, this, [this]() { emit EditRequested(QString(), QString()); });

	auto header = new QHBoxLayout;
	header->addWidget(Look::Label(this, "title", QTStr("JCStream.Platforms")));
	header->addStretch();
	header->addWidget(add);

	auto content = new QWidget(this);
	list = new QVBoxLayout(content);
	list->setContentsMargins(0, 0, 0, 0);
	list->setSpacing(0);
	list->addStretch();

	auto scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(4);
	layout->addLayout(header);
	layout->addWidget(scroll, 1);

	connect(engine, &MultistreamEngine::DestinationsChanged, this, &PlatformsPanel::Rebuild);
	connect(engine, &MultistreamEngine::StatusChanged, this, &PlatformsPanel::Update);
	Rebuild();
}

void PlatformsPanel::Rebuild()
{
	for (const auto &[id, row] : rows) {
		row.widget->hide();
		/* The change may come from the menu of the row. */
		row.widget->deleteLater();
	}
	rows.clear();

	const auto addRow = [this](const QString &platform, const QString &id, const QString &name, bool vertical) {
		auto widget = new QWidget(list->parentWidget());
		widget->setProperty("platform", platform);
		widget->setProperty("destination", id);
		widget->setCursor(Qt::PointingHandCursor);
		widget->setToolTip(QTStr("JCStream.Platforms.Hint"));
		widget->installEventFilter(this);

		auto logo = new QLabel(widget);
		logo->setPixmap(Look::PlatformLogo(platform, 28, devicePixelRatioF()));
		auto title = Look::Label(widget, "strong", name);
		title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		auto format = Look::Label(
			widget, "muted", QTStr(vertical ? "JCStream.Studio.Vertical" : "JCStream.Studio.Horizontal"));
		auto status = Look::Label(widget, "muted");

		auto names = new QVBoxLayout;
		names->setSpacing(0);
		names->addWidget(title);
		names->addWidget(format);
		auto layout = new QHBoxLayout(widget);
		layout->setContentsMargins(0, 4, 2, 4);
		layout->setSpacing(10);
		layout->addWidget(logo);
		layout->addLayout(names, 1);
		layout->addWidget(status);

		list->insertWidget(list->count() - 1, widget);
		rows[id.isEmpty() ? platform : id] = {widget, status};
	};

	const auto &destinations = engine->Destinations();
	const auto addAll = [&](const QString &platform) {
		bool any = false;
		for (const Destination &destination : destinations) {
			if (destination.platform == platform) {
				addRow(platform, destination.id, destination.name, destination.vertical);
				any = true;
			}
		}
		return any;
	};
	for (const char *platform : mainPlatforms) {
		if (!addAll(platform)) {
			const Platform known = GetPlatform(platform);
			addRow(platform, QString(), known.name, known.vertical);
		}
	}
	for (const Platform &platform : Platforms()) {
		if (std::find_if(std::begin(mainPlatforms), std::end(mainPlatforms), [&platform](const char *id) {
			    return strcmp(id, platform.id) == 0;
		    }) == std::end(mainPlatforms)) {
			addAll(platform.id);
		}
	}
	Update();
}

void PlatformsPanel::Update()
{
	const bool rehearsing = engine->IsRehearsing();
	add->setEnabled(!rehearsing);
	for (const auto &[id, row] : rows) {
		const Destination *destination = engine->Find(id);
		Text text = {"JCStream.Studio.Platform.None", "muted"};
		if (destination) {
			text = rehearsing ? Text{"JCStream.Studio.Platform.Rehearsal", "muted"}
					  : Describe(*destination, engine->GetStatus(id));
		}
		const QString translated = QTStr(text.text);
		if (row.status->text() != translated) {
			row.status->setText(translated);
		}
		Look::SetKind(row.status, text.kind);
		const QString error = destination ? engine->GetStatus(id).error : QString();
		row.widget->setToolTip(error.isEmpty() ? QTStr("JCStream.Platforms.Hint") : error);
	}
}

bool PlatformsPanel::eventFilter(QObject *object, QEvent *event)
{
	if (event->type() == QEvent::MouseButtonRelease) {
		const auto mouse = static_cast<QMouseEvent *>(event);
		const QString id = object->property("destination").toString();
		const QString platform = object->property("platform").toString();
		if (engine->IsRehearsing()) {
			return true;
		}
		if (!id.isEmpty() && (mouse->button() == Qt::RightButton || engine->IsActive(id))) {
			ShowMenu(id, mouse->globalPosition().toPoint());
		} else if (mouse->button() == Qt::LeftButton) {
			emit EditRequested(platform, id);
		}
		return true;
	}
	return QWidget::eventFilter(object, event);
}

void PlatformsPanel::ShowMenu(const QString &id, const QPoint &position)
{
	const Destination *destination = engine->Find(id);
	if (!destination) {
		return;
	}
	const QString name = destination->name;
	const QString platform = destination->platform;
	const bool active = engine->IsActive(id);

	QMenu menu(this);
	QAction *use = menu.addAction(QTStr("JCStream.Studio.Platform.Use"));
	use->setCheckable(true);
	use->setChecked(destination->enabled);
	use->setEnabled(!active);
	QAction *edit = menu.addAction(QTStr("JCStream.Destination.Edit"));
	edit->setEnabled(!active);
	QAction *toggle = menu.addAction(QTStr(active ? "JCStream.Destination.Stop" : "JCStream.Destination.Start"));
	toggle->setEnabled(active || destination->IsComplete());
	menu.addSeparator();
	QAction *remove = menu.addAction(QTStr("JCStream.Destination.Remove"));
	remove->setEnabled(!active);

	const QAction *chosen = menu.exec(position);
	if (!chosen) {
		return;
	}
	if (chosen == use) {
		engine->SetEnabled(id, use->isChecked());
	} else if (chosen == edit) {
		emit EditRequested(platform, id);
	} else if (chosen == toggle) {
		if (active) {
			engine->Stop(id);
		} else {
			engine->Start(id);
		}
	} else if (chosen == remove &&
		   QMessageBox::question(this, QTStr("JCStream.Destination.Remove"),
					 QTStr("JCStream.Destination.RemoveQuestion").arg(name)) == QMessageBox::Yes) {
		engine->RemoveDestination(id);
	}
}

} // namespace JCStream
