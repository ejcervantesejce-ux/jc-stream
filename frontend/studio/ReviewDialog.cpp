#include "ReviewDialog.hpp"
#include "Look.hpp"

#include <OBSApp.hpp>

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_ReviewDialog.cpp"

namespace JCStream {

namespace {

constexpr int interval = 1000;
/** The speed goes up and down, so it has to be higher than what is sent. */
constexpr double speedMargin = 1.3;

const char *FixText(ReviewItem::Fix fix)
{
	switch (fix) {
	case ReviewItem::Fix::Scenes:
		return "JCStream.Worship.SetUp";
	case ReviewItem::Fix::Cameras:
		return "JCStream.Studio.Review.Fix.Cameras";
	case ReviewItem::Fix::Lyrics:
		return "JCStream.Studio.Review.Fix.Lyrics";
	case ReviewItem::Fix::Sound:
		return "JCStream.Studio.Review.Fix.Sound";
	case ReviewItem::Fix::Unmute:
		return "JCStream.Studio.Review.Fix.Unmute";
	case ReviewItem::Fix::Platform:
		return "JCStream.Studio.Review.Fix.Platform";
	case ReviewItem::Fix::None:
		break;
	}
	return "";
}

bool Same(const ReviewItem &a, const ReviewItem &b)
{
	return a.good == b.good && a.title == b.title && a.detail == b.detail;
}

} // namespace

ReviewDialog::ReviewDialog(QWidget *parent, std::function<std::vector<ReviewItem>()> check_, int neededKbps, bool live)
	: QDialog(parent),
	  check(std::move(check_)),
	  needed(neededKbps)
{
	setWindowTitle(QTStr("JCStream.Studio.Review"));
	setMinimumWidth(600);
	Look::Apply(this);

	list = new QVBoxLayout;
	list->setSpacing(0);

	auto rehearse = Look::Button(this, "line", QTStr("JCStream.Rehearsal.Start"), "flask-conical");
	connect(rehearse, &QPushButton::clicked, this, [this]() { done(Rehearse); });
	stream = Look::Button(this, "gold", "", "radio");
	connect(stream, &QPushButton::clicked, this, [this]() { done(Stream); });
	auto close = Look::Button(this, "line", QTStr("Close"));
	connect(close, &QPushButton::clicked, this, &QDialog::reject);
	rehearse->setVisible(!live);
	stream->setVisible(!live);
	close->setVisible(live);

	auto buttons = new QHBoxLayout;
	buttons->addWidget(rehearse);
	buttons->addStretch();
	buttons->addWidget(close);
	buttons->addWidget(stream);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(24, 20, 24, 20);
	layout->setSpacing(12);
	layout->addWidget(Look::Label(this, "big", QTStr("JCStream.Studio.Review")));
	layout->addLayout(list);
	layout->addSpacing(6);
	layout->addLayout(buttons);

	connect(&timer, &QTimer::timeout, this, &ReviewDialog::Update);
	timer.start(interval);
	Update();

	/* While streaming it would take away the internet that the stream needs. */
	if (!live && needed > 0) {
		connect(&speedTest, &SpeedTest::Finished, this, [this](int result) {
			measured = true;
			kbps = result;
			UpdateInternet();
		});
		UpdateInternet();
		speedTest.Start();
	}
}

QWidget *ReviewDialog::AddRow(const QString &icon, const QColor &color, const ReviewItem &item)
{
	auto row = new QWidget(this);
	auto image = new QLabel(row);
	image->setPixmap(Look::Pixmap(icon, color, 21, devicePixelRatioF()));
	auto detail = Look::Label(row, "muted", item.detail);
	detail->setWordWrap(true);

	auto texts = new QVBoxLayout;
	texts->setSpacing(1);
	texts->addWidget(Look::Label(row, "strong", item.title));
	texts->addWidget(detail);

	auto layout = new QHBoxLayout;
	layout->setContentsMargins(2, 11, 2, 11);
	layout->setSpacing(13);
	layout->addWidget(image);
	layout->addLayout(texts, 1);
	if (item.fix != ReviewItem::Fix::None) {
		auto fix = Look::Button(row, "small", QTStr(FixText(item.fix)));
		connect(fix, &QPushButton::clicked, this, [this, item]() {
			chosen = item;
			done(Fixing);
		});
		layout->addWidget(fix);
	}

	auto line = new QFrame(row);
	line->setProperty("kind", QStringLiteral("line"));
	auto outer = new QVBoxLayout(row);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);
	outer->addLayout(layout);
	outer->addWidget(line);
	return row;
}

void ReviewDialog::Update()
{
	std::vector<ReviewItem> items = check();
	if (!shown.empty() && std::equal(items.begin(), items.end(), shown.begin(), shown.end(), Same)) {
		return;
	}
	while (QLayoutItem *item = list->takeAt(0)) {
		if (item->widget() != internet) {
			item->widget()->deleteLater();
		}
		delete item;
	}
	bool good = true;
	for (const ReviewItem &item : items) {
		good &= item.good;
		list->addWidget(AddRow(item.good ? "circle-check" : "circle-alert",
				       item.good ? Look::good : Look::warning, item));
	}
	if (internet) {
		list->addWidget(internet);
	}
	stream->setText(QTStr(good ? "JCStream.Studio.Stream" : "JCStream.Studio.Review.StreamAnyway"));
	/* Without any platform there would be nothing to start. */
	stream->setEnabled(std::none_of(items.begin(), items.end(), [](const ReviewItem &item) {
		return item.fix == ReviewItem::Fix::Platform && item.platform.isEmpty();
	}));
	shown = std::move(items);
}

void ReviewDialog::UpdateInternet()
{
	delete internet;
	const QString title = QTStr("JCStream.Studio.Internet");
	const QString speed = QString::number(kbps / 1000.0, 'f', 1);
	const QString required = QString::number(needed / 1000.0, 'f', 1);
	if (!measured) {
		internet = AddRow("loader", Look::muted, {true, title, QTStr("JCStream.Studio.Internet.Measuring")});
	} else if (kbps == 0) {
		internet = AddRow("circle-alert", Look::warning,
				  {false, title, QTStr("JCStream.Studio.Internet.Unknown")});
	} else if (kbps < needed * speedMargin) {
		internet = AddRow("circle-alert", Look::warning,
				  {false, title, QTStr("JCStream.Studio.Internet.Low").arg(speed, required)});
	} else {
		internet = AddRow("circle-check", Look::good,
				  {true, title, QTStr("JCStream.Studio.Internet.Good").arg(speed, required)});
	}
	list->addWidget(internet);
}

} // namespace JCStream
