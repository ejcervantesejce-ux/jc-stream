#include "PlatformsDock.hpp"
#include "DestinationDialog.hpp"
#include "MultistreamEngine.hpp"

#include <OBSApp.hpp>

#include <QEvent>
#include <QGridLayout>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_PlatformsDock.cpp"

namespace JCStream {

namespace {

constexpr int iconSize = 28;

struct Brand {
	const char *platform;
	const char *color;
	/** Always has a button. The others only get one once they have a destination. */
	bool always;
};

/* In the order of the buttons. Each one has its logo in images/platforms. */
constexpr Brand brands[] = {
	{"facebook", "#0866ff", true}, {"instagram", "#e4405f", true}, {"tiktok", "#000000", true},
	{"youtube", "#ff0000", true},  {"kick", "#53fc18", false},
};

constexpr const char *statusTexts[] = {
	"JCStream.Platforms.NeedsKey", "JCStream.Platforms.NeedsNewKey", "JCStream.Platforms.Ready",
	"JCStream.Platforms.Off",      "JCStream.Platforms.Connecting",  "JCStream.Platforms.Live",
	"JCStream.Platforms.Error",    "JCStream.Platforms.Delayed",
};

/** The logo on the color of the platform, with a dot for the status if it has a color. */
QIcon DrawIcon(const Brand &brand, const QColor &dot, qreal ratio)
{
	QPixmap pixmap(QSize(iconSize, iconSize) * ratio);
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);

	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	/* The outline keeps the black of TikTok visible on the dark themes. */
	painter.setPen(QColor(255, 255, 255, 70));
	painter.setBrush(QColor(brand.color));
	painter.drawRoundedRect(QRectF(0.5, 0.5, iconSize - 1, iconSize - 1), 6, 6);

	const QIcon logo(QStringLiteral(":/res/images/platforms/%1.svg").arg(brand.platform));
	logo.paint(&painter, QRect(6, 6, iconSize - 12, iconSize - 12));

	if (dot.isValid()) {
		painter.setPen(QPen(Qt::white, 1.5));
		painter.setBrush(dot);
		painter.drawEllipse(QRectF(iconSize - 11, iconSize - 11, 10, 10));
	}
	return QIcon(pixmap);
}

} // namespace

PlatformsDock::PlatformsDock(QWidget *parent, MultistreamEngine *engine_) : QWidget(parent), engine(engine_)
{
	auto content = new QWidget(this);
	grid = new QGridLayout(content);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setSpacing(4);

	ensurePolished();
	int textWidth = 0;
	for (const char *text : statusTexts) {
		textWidth = std::max(textWidth, fontMetrics().horizontalAdvance(QTStr(text)));
	}

	const int textHeight = std::max(iconSize, fontMetrics().lineSpacing() * 2);
	const int buttonWidth = textWidth + iconSize + 20;

	for (const Brand &brand : brands) {
		const QString platform = brand.platform;
		auto button = new QPushButton(content);
		button->setIconSize(QSize(iconSize, iconSize));
		/* The themes fix the height of the buttons to a single line. */
		button->setStyleSheet(
			QStringLiteral(
				"text-align: left; margin: 0; padding: 1px 6px; min-height: %1px; max-height: %1px;")
				.arg(textHeight));
		button->setMinimumWidth(buttonWidth);
		connect(button, &QPushButton::clicked, this, [this, platform]() { Open(platform); });
		buttons.emplace(platform, Button{button});
	}

	scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);
	scroll->setMinimumWidth(buttonWidth);
	scroll->viewport()->installEventFilter(this);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	layout->addWidget(scroll);

	connect(engine, &MultistreamEngine::DestinationsChanged, this, &PlatformsDock::Update);
	connect(engine, &MultistreamEngine::StatusChanged, this, &PlatformsDock::Update);

	Update();
}

bool PlatformsDock::eventFilter(QObject *object, QEvent *event)
{
	if (object == scroll->viewport() && event->type() == QEvent::Resize) {
		Arrange();
	}
	return QWidget::eventFilter(object, event);
}

std::vector<const Destination *> PlatformsDock::DestinationsOf(const QString &platform) const
{
	std::vector<const Destination *> result;
	for (const Destination &destination : engine->Destinations()) {
		if (destination.platform == platform) {
			result.push_back(&destination);
		}
	}
	return result;
}

PlatformsDock::Summary PlatformsDock::Describe(const Destination &destination) const
{
	const Status status = engine->GetStatus(destination.id);
	switch (status.state) {
	case State::Connecting:
		if (status.remaining > 0) {
			return {"JCStream.Platforms.Delayed", Mark::Pending};
		}
		return {"JCStream.Platforms.Connecting", Mark::Pending};
	case State::Reconnecting:
		return {"JCStream.Platforms.Connecting", Mark::Pending};
	case State::Live:
	case State::Stopping:
		return {"JCStream.Platforms.Live", Mark::Live};
	case State::Error:
		return {"JCStream.Platforms.Error", Mark::Error};
	case State::Idle:
		break;
	}
	if (!destination.enabled) {
		return {"JCStream.Platforms.Off", Mark::Off};
	}
	if (!destination.IsComplete()) {
		return {"JCStream.Platforms.NeedsKey", Mark::Missing};
	}
	if (destination.NeedsNewKey()) {
		return {"JCStream.Platforms.NeedsNewKey", Mark::Pending};
	}
	return {"JCStream.Platforms.Ready", Mark::Ready};
}

PlatformsDock::Summary PlatformsDock::DescribeAll(const std::vector<const Destination *> &destinations) const
{
	/* A key that is missing goes before the accounts that are ready. */
	const auto urgency = [](const Summary &summary) {
		switch (summary.mark) {
		case Mark::Error:
			return 5;
		case Mark::Pending:
			return 4;
		case Mark::Live:
			return 3;
		case Mark::Missing:
			return 2;
		case Mark::Ready:
			return 1;
		case Mark::Off:
			break;
		}
		return 0;
	};

	Summary result = {"JCStream.Platforms.NeedsKey", Mark::Missing};
	for (size_t i = 0; i < destinations.size(); i++) {
		const Summary summary = Describe(*destinations[i]);
		if (i == 0 || urgency(summary) > urgency(result)) {
			result = summary;
		}
	}
	return result;
}

void PlatformsDock::Update()
{
	bool visibleChanged = false;

	for (const Brand &brand : brands) {
		Button &button = buttons.at(brand.platform);
		const auto destinations = DestinationsOf(brand.platform);

		const bool visible = brand.always || !destinations.empty();
		visibleChanged |= visible == button.widget->isHidden();
		button.widget->setVisible(visible);
		/* The report of a rehearsal is about the platforms that it started with. */
		button.widget->setEnabled(!engine->IsRehearsing());

		const Summary summary = DescribeAll(destinations);
		if (button.text == summary.text) {
			continue;
		}
		button.text = summary.text;

		QColor dot;
		switch (summary.mark) {
		case Mark::Pending:
			dot = QColor("#d08700");
			break;
		case Mark::Ready:
			dot = QColor("#1f9d55");
			break;
		case Mark::Live:
			dot = QColor("#3b82f6");
			break;
		case Mark::Error:
			dot = QColor("#e5484d");
			break;
		case Mark::Missing:
		case Mark::Off:
			break;
		}

		const QString name = GetPlatform(brand.platform).name;
		const QString status = QTStr(summary.text);
		button.widget->setIcon(DrawIcon(brand, dot, devicePixelRatioF()));
		button.widget->setText(name + "\n" + status);
		button.widget->setAccessibleName(name + ": " + status);
		button.widget->setToolTip(name + ": " + status + "\n" + QTStr("JCStream.Platforms.Hint"));
	}

	if (visibleChanged) {
		columns = 0;
	}
	Arrange();
}

void PlatformsDock::Arrange()
{
	std::vector<QPushButton *> visible;
	for (const Brand &brand : brands) {
		QPushButton *button = buttons.at(brand.platform).widget;
		if (!button->isHidden()) {
			visible.push_back(button);
		}
	}

	const int count = (int)visible.size();
	const int buttonWidth = visible.front()->minimumWidth() + grid->spacing();
	int fit = std::clamp((scroll->viewport()->width() + grid->spacing()) / buttonWidth, 1, count);
	/* Three and one would look like a mistake. */
	if (fit == 3 && count == 4) {
		fit = 2;
	}
	if (fit == columns) {
		return;
	}

	for (QPushButton *button : visible) {
		grid->removeWidget(button);
	}
	for (int i = 0; i < std::max(grid->rowCount(), grid->columnCount()); i++) {
		grid->setRowStretch(i, 0);
		grid->setColumnStretch(i, 0);
	}

	columns = fit;
	for (int i = 0; i < count; i++) {
		grid->addWidget(visible[i], i / columns, i % columns);
		grid->setColumnStretch(i % columns, 1);
	}
	grid->setRowStretch((count + columns - 1) / columns, 1);
}

void PlatformsDock::Open(const QString &id)
{
	const auto destinations = DestinationsOf(id);

	if (destinations.empty()) {
		const Platform platform = GetPlatform(id);
		Destination destination;
		destination.platform = platform.id;
		destination.name = platform.name;
		destination.server = platform.server;
		destination.vertical = platform.vertical;
		Edit(destination);
		return;
	}

	if (destinations.size() == 1 && !engine->IsActive(destinations.front()->id)) {
		Edit(*destinations.front());
		return;
	}

	/* The menu chooses between several accounts, and tells why one that is live cannot be changed. */
	QMenu menu(this);
	for (const Destination *destination : destinations) {
		const bool active = engine->IsActive(destination->id);
		QString name = destination->name;
		name.replace("&", "&&");
		const QString text = active ? QTStr("JCStream.Platforms.Locked") : QTStr(Describe(*destination).text);
		QAction *action = menu.addAction(name + " · " + text);
		action->setData(destination->id);
		action->setEnabled(!active);
	}

	QPushButton *button = buttons.at(id).widget;
	const QAction *chosen = menu.exec(button->mapToGlobal(QPoint(0, button->height())));
	const Destination *destination = chosen ? engine->Find(chosen->data().toString()) : nullptr;
	if (destination) {
		Edit(*destination);
	}
}

void PlatformsDock::Edit(const Destination &destination)
{
	DestinationDialog dialog(this, destination);
	dialog.ShowOnlyPlatformFields();
	if (dialog.exec() == QDialog::Accepted) {
		engine->SetDestination(dialog.GetDestination());
	}
}

} // namespace JCStream
