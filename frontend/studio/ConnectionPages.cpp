#include "ConnectionPages.hpp"
#include "CardLayout.hpp"
#include "Look.hpp"

#include <worship/WorshipDock.hpp>

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "moc_ConnectionPages.cpp"

namespace JCStream {

namespace {

constexpr int interval = 2000;

const char *MomentName(Moment moment)
{
	switch (moment) {
	case Moment::Welcome:
		return "JCStream.Worship.Welcome";
	case Moment::Worship:
		return "JCStream.Worship.Worship";
	case Moment::Sermon:
		return "JCStream.Worship.Sermon";
	case Moment::Verse:
		return "JCStream.Worship.Verse";
	}
	return "";
}

} // namespace

CamerasPage::CamerasPage(QWidget *parent, WorshipDock *worship_) : QWidget(parent), worship(worship_)
{
	change = Look::Button(this, "small", "", "pencil");
	change->setEnabled(WorshipScenes::Supported());
	connect(change, &QPushButton::clicked, worship, &WorshipDock::SetUp);
	phone = Look::Button(this, "small", QTStr("JCStream.Phone.Connect"), "smartphone");
	connect(phone, &QPushButton::clicked, worship, &WorshipDock::ConnectPhone);

	auto header = new QHBoxLayout;
	header->setSpacing(10);
	header->addWidget(Look::Label(this, "title", QTStr("JCStream.Studio.Cameras")));
	header->addWidget(Look::Label(this, "muted", QTStr("JCStream.Studio.Cameras.Help")));
	header->addStretch();
	header->addWidget(phone);
	header->addWidget(change);

	empty = Look::Label(this, "text", QTStr("JCStream.Worship.Empty"));
	empty->setWordWrap(true);
	grid = new QWidget(this);
	new CardLayout(grid, 220, 3);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(10);
	layout->addLayout(header);
	layout->addWidget(empty);
	layout->addWidget(grid);
	layout->addStretch();

	connect(&worship->Scenes(), &WorshipScenes::ScenesChanged, this, &CamerasPage::Update);
	connect(&timer, &QTimer::timeout, this, &CamerasPage::Update);
	timer.start(interval);
	Update();
}

void CamerasPage::Update()
{
	monitor.Check();

	struct Line {
		QString name;
		QString camera;
		QString state;
		const char *kind;
	};
	std::vector<Line> lines;
	const bool exists = worship->Scenes().Exists();
	if (exists) {
		for (const auto &[moment, camera] : worship->Scenes().SelectedCameras()) {
			if (!HasCamera(moment)) {
				continue;
			}
			Line line = {QTStr(MomentName(moment)), QTStr("JCStream.Worship.NoCamera"), QString(), "muted"};
			if (camera) {
				line.camera = camera->name;
				OBSSourceAutoRelease source = obs_get_source_by_uuid(QT_TO_UTF8(camera->sourceUuid));
				const bool image = camera->phone ? monitor.IsSending(camera->phone)
								 : source && obs_source_get_width(source) > 0;
				line.state = QTStr(image ? "JCStream.Studio.Cameras.Good"
							 : "JCStream.Studio.Cameras.NoImage");
				line.kind = image ? "good" : "warn";
			}
			lines.push_back(line);
		}
	}

	QString summary = exists ? "1" : "0";
	for (const Line &line : lines) {
		summary += line.name + '\n' + line.camera + '\n' + line.state + '\n';
	}
	if (summary == shown) {
		return;
	}
	shown = summary;

	empty->setVisible(!exists);
	grid->setVisible(exists);
	phone->setVisible(!PhoneCamera::InUse().empty());
	change->setText(QTStr(exists ? "JCStream.Studio.Cameras.Change" : "JCStream.Worship.SetUp"));

	while (QLayoutItem *item = grid->layout()->takeAt(0)) {
		delete item->widget();
		delete item;
	}
	for (const Line &line : lines) {
		auto card = new QFrame(grid);
		card->setStyleSheet("QFrame { background: #2a251d; border-radius: 10px; }");
		auto camera = Look::Label(card, "muted", line.camera);
		camera->setToolTip(line.camera);
		camera->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		auto layout = new QVBoxLayout(card);
		layout->setContentsMargins(14, 10, 14, 10);
		layout->setSpacing(2);
		layout->addWidget(Look::Label(card, "strong", line.name));
		layout->addWidget(camera);
		layout->addWidget(Look::Label(card, line.kind, line.state));
		grid->layout()->addWidget(card);
		card->show();
	}
	grid->updateGeometry();
}

LyricsPage::LyricsPage(QWidget *parent, WorshipDock *worship_) : QWidget(parent), worship(worship_)
{
	state = Look::Label(this, "good");
	state->setWordWrap(true);
	address = Look::Label(this, "muted");
	address->setTextInteractionFlags(Qt::TextSelectableByMouse);
	auto help = Look::Label(this, "text", QTStr("JCStream.Studio.Lyrics.Help"));
	help->setWordWrap(true);
	auto change = Look::Button(this, "small", QTStr("JCStream.Studio.Lyrics.Change"), "pencil");
	change->setEnabled(WorshipScenes::Supported());
	connect(change, &QPushButton::clicked, worship, &WorshipDock::SetUp);

	auto header = new QHBoxLayout;
	header->addWidget(Look::Label(this, "title", "JC Lyrics"));
	header->addStretch();
	header->addWidget(change);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(8);
	layout->addLayout(header);
	layout->addWidget(state);
	layout->addWidget(address);
	layout->addWidget(help);
	layout->addStretch();

	connect(&worship->Scenes(), &WorshipScenes::ScenesChanged, this, &LyricsPage::Update);
	connect(&worship->Scenes(), &WorshipScenes::LyricsStateChanged, this, &LyricsPage::Update);
	Update();
}

void LyricsPage::Update()
{
	const WorshipScenes &scenes = worship->Scenes();
	const char *text = "JCStream.Worship.Lyrics.Connecting";
	const char *kind = "muted";
	if (!WorshipScenes::Supported()) {
		text = "JCStream.Worship.Unsupported";
		kind = "warn";
	} else if (!scenes.Exists()) {
		text = "JCStream.Studio.Lyrics.NoScenes";
	} else if (scenes.GetLyricsState() == WorshipScenes::LyricsState::Online) {
		text = "JCStream.Worship.Lyrics.Online";
		kind = "good";
	} else if (scenes.GetLyricsState() == WorshipScenes::LyricsState::Offline) {
		text = "JCStream.Worship.Lyrics.Offline";
		kind = "warn";
	}
	state->setText(QTStr(text));
	Look::SetKind(state, kind);
	const QUrl url = scenes.Exists() ? scenes.Address() : QUrl();
	address->setText(url.isValid() ? url.toDisplayString() : QString());
	address->setVisible(url.isValid());
}

} // namespace JCStream
