#include "WorshipDock.hpp"
#include "PhoneDialog.hpp"
#include "SceneButton.hpp"
#include "WorshipSetupDialog.hpp"

#include <studio/CardLayout.hpp>
#include <studio/Look.hpp>

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>
#include <vertical-scroll-area.hpp>

#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScrollBar>
#include <QVBoxLayout>

#include "moc_WorshipDock.cpp"

namespace JCStream {

namespace {

struct ButtonText {
	const char *name;
	const char *help;
};

ButtonText Describe(Moment moment)
{
	switch (moment) {
	case Moment::Welcome:
		return {"JCStream.Worship.Welcome", "JCStream.Worship.Welcome.Help"};
	case Moment::Worship:
		return {"JCStream.Worship.Worship", "JCStream.Worship.Worship.Help"};
	case Moment::Sermon:
		return {"JCStream.Worship.Sermon", "JCStream.Worship.Sermon.Help"};
	case Moment::Verse:
		return {"JCStream.Worship.Verse", "JCStream.Worship.Verse.Help"};
	}
	return {"", ""};
}

constexpr int phoneInterval = 2000;
constexpr int countdownInterval = 250;

} // namespace

WorshipDock::WorshipDock(QWidget *parent, bool cards_) : QWidget(parent), cards(cards_)
{
	auto content = new QWidget(this);
	auto layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 0, 0);

	help = new QLabel(QTStr(WorshipScenes::Supported() ? "JCStream.Worship.Empty" : "JCStream.Worship.Unsupported"),
			  this);
	help->setWordWrap(true);
	help->setAlignment(Qt::AlignCenter);
	layout->addWidget(help);

	QWidget *grid = nullptr;
	CardLayout *cardLayout = nullptr;
	if (cards) {
		grid = new QWidget(content);
		cardLayout = new CardLayout(grid, 142, 5);
		QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
		policy.setHeightForWidth(true);
		grid->setSizePolicy(policy);
		layout->addWidget(grid);
	}

	for (Moment moment : allMoments) {
		auto button = cards ? new SceneButton(grid, SceneButton::Style::SceneCard) : new SceneButton(this);
		button->SetKey((int)moment + 1);
		button->SetHelp(QTStr(Describe(moment).help));
		connect(button, &SceneButton::Clicked, this, [this, moment]() { Show(moment); });
		button->Menu()->addAction(QTStr("JCStream.Buttons.Rename"), this, [this, moment]() { Rename(moment); });
		buttons[moment] = button;
		if (cards) {
			cardLayout->addWidget(button);
		} else {
			layout->addWidget(button);
		}
	}

	sceneButtons = new SceneButtonsPanel(this, &scenes, otherScenes, SceneButtonsPanel::Show::Everything,
					     cardLayout);
	if (!cards) {
		layout->addWidget(sceneButtons);
	}

	countdownState = new QLabel(this);
	countdownState->setWordWrap(true);
	countdownState->setAlignment(Qt::AlignCenter);
	layout->addWidget(countdownState);

	lyrics = new QLabel(this);
	lyrics->setWordWrap(true);
	lyrics->setAlignment(Qt::AlignCenter);
	layout->addWidget(lyrics);

	phones = new QLabel(this);
	phones->setWordWrap(true);
	phones->setAlignment(Qt::AlignCenter);
	layout->addWidget(phones);

	layout->addStretch();

	scroll = new VScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);

	auto outer = new QVBoxLayout(this);
	if (cards) {
		outer->setContentsMargins(0, 0, 0, 0);
		auto header = new QHBoxLayout;
		header->setSpacing(10);
		header->addWidget(Look::Label(this, "title", QTStr("JCStream.Studio.Moments")));
		header->addWidget(Look::Label(this, "muted", QTStr("JCStream.Studio.Moments.Help")));
		header->addStretch();
		QPushButton *add = sceneButtons->AddButton();
		Look::SetKind(add, "small");
		add->setIcon(Look::TextIcon("plus"));
		add->setIconSize(Look::iconWithText);
		add->setText(QTStr("JCStream.Studio.Add"));
		header->addWidget(add);
		outer->addLayout(header);
	} else {
		outer->setContentsMargins(4, 4, 4, 4);
	}
	outer->addWidget(scroll, 1);

	connectPhone = new QPushButton(QTStr("JCStream.Phone.Connect"), this);
	connect(connectPhone, &QPushButton::clicked, this, &WorshipDock::ConnectPhone);
	outer->addWidget(connectPhone);

	setUp = new QPushButton(this);
	setUp->setEnabled(WorshipScenes::Supported());
	connect(setUp, &QPushButton::clicked, this, &WorshipDock::SetUp);
	outer->addWidget(setUp);

	connect(&scenes, &WorshipScenes::ScenesChanged, this, &WorshipDock::UpdateScenes);
	connect(&scenes, &WorshipScenes::CurrentChanged, this, &WorshipDock::UpdateCurrent);
	connect(&scenes, &WorshipScenes::LyricsStateChanged, this, &WorshipDock::UpdateLyricsState);

	connect(&otherScenes, &SceneButtons::ListChanged, this, &WorshipDock::UpdateWidth);

	connect(&countdownTimer, &QTimer::timeout, this, &WorshipDock::UpdateCountdown);
	countdownTimer.start(countdownInterval);
	UpdateCountdown();

	connect(&phoneTimer, &QTimer::timeout, this, &WorshipDock::UpdatePhones);
	phoneTimer.start(phoneInterval);

	UpdateScenes();
	UpdateLyricsState();
}

void WorshipDock::UpdateScenes()
{
	const bool exists = scenes.Exists();
	help->setVisible(!exists);
	lyrics->setVisible(exists && !cards);
	for (auto &[moment, button] : buttons) {
		button->setVisible(exists);
		OBSSource scene = scenes.Find(moment);
		button->SetScene(scene ? QT_UTF8(obs_source_get_uuid(scene)) : QString());
		const QString label = scene ? SceneButtons::Label(scene) : QString();
		button->SetText(label.isEmpty() ? QTStr(Describe(moment).name) : label);
	}
	if (cards) {
		/* The cameras have a page of their own. */
		setUp->setVisible(!exists);
		Look::SetKind(setUp, "gold");
	}
	setUp->setText(QTStr(exists ? "JCStream.Worship.Change" : "JCStream.Worship.SetUp"));
	UpdateCurrent();
	UpdatePhones();
	UpdateWidth();
}

void WorshipDock::UpdateWidth()
{
	if (cards) {
		return;
	}
	/* Otherwise the scroll bar would cover the buttons when there are many. */
	QLayout *layout = scroll->widget()->layout();
	layout->activate();
	scroll->setMinimumWidth(layout->totalMinimumSize().width() + scroll->verticalScrollBar()->sizeHint().width());
}

void WorshipDock::UpdateCurrent()
{
	const std::optional<Moment> current = scenes.Current();
	for (auto &[moment, button] : buttons) {
		button->SetOnAir(current == moment);
	}
}

void WorshipDock::UpdateCountdown()
{
	const Countdown::Status status = Countdown::Current();
	countdownState->setVisible(status.scene != nullptr && !cards);
	if (!status.scene) {
		if (!countdownState->text().isEmpty()) {
			countdownState->clear();
			emit CountdownChanged(QString(), true);
		}
		return;
	}

	QString text;
	const bool good = status.next && !status.videoMissing;
	if (status.videoMissing) {
		text = QTStr("JCStream.Countdown.VideoMissing");
	} else if (!status.next) {
		text = QTStr("JCStream.Countdown.NextMissing");
	} else {
		/* Rounded up, so it reaches zero when the scene changes. */
		const int64_t seconds = (std::max<int64_t>(status.left, 0) + 999) / 1000;
		QString next = SceneButtons::Label(status.next);
		if (next.isEmpty()) {
			next = QT_UTF8(obs_source_get_name(status.next));
		}
		text = QTStr("JCStream.Countdown.Left")
			       .arg(status.left < 0 ? QStringLiteral("…")
						    : QStringLiteral("%1:%2")
							      .arg(seconds / 60)
							      .arg(seconds % 60, 2, 10, QChar('0')),
				    next);
	}
	if (countdownState->text() != text) {
		countdownState->setText(text);
		setClasses(countdownState, good ? "text-success" : "text-warning");
		emit CountdownChanged(text, good);
	}
}

void WorshipDock::UpdateLyricsState()
{
	switch (scenes.GetLyricsState()) {
	case WorshipScenes::LyricsState::Unknown:
		lyrics->setText(QTStr("JCStream.Worship.Lyrics.Connecting"));
		setClasses(lyrics, "text-muted");
		break;
	case WorshipScenes::LyricsState::Offline:
		lyrics->setText(QTStr("JCStream.Worship.Lyrics.Offline"));
		setClasses(lyrics, "text-warning");
		break;
	case WorshipScenes::LyricsState::Online:
		lyrics->setText(QTStr("JCStream.Worship.Lyrics.Online"));
		setClasses(lyrics, "text-success");
		break;
	}
}

void WorshipDock::UpdatePhones()
{
	if (cards) {
		phones->hide();
		connectPhone->hide();
		return;
	}
	const std::vector<int> inUse = PhoneCamera::InUse();
	phones->setVisible(!inUse.empty());
	connectPhone->setVisible(!inUse.empty());

	monitor.Check();
	bool allSending = true;
	QStringList lines;
	for (int phone : inUse) {
		const bool sending = monitor.IsSending(phone);
		allSending = allSending && sending;
		lines.append(QTStr(sending ? "JCStream.Phone.Connected" : "JCStream.Phone.Waiting")
				     .arg(PhoneCamera::Name(phone)));
	}

	const QString text = lines.join('\n');
	if (phones->text() != text) {
		phones->setText(text);
		setClasses(phones, allSending ? "text-success" : "text-warning");
	}
}

void WorshipDock::Show(Moment moment)
{
	if (scenes.Find(moment)) {
		scenes.Show(moment);
	} else {
		/* Its scene was deleted. */
		SetUp();
	}
	/* The click changes the button, even if the scene stays the same. */
	UpdateCurrent();
}

void WorshipDock::Rename(Moment moment)
{
	OBSSource scene = scenes.Find(moment);
	if (!scene) {
		SetUp();
		return;
	}
	QString label = SceneButtons::Label(scene);
	if (label.isEmpty()) {
		label = QTStr(Describe(moment).name);
	}
	if (SceneButton::AskLabel(this, label)) {
		otherScenes.SetLabel(scene, label);
		UpdateScenes();
	}
}

void WorshipDock::SetUp()
{
	WorshipSetupDialog dialog(this, &scenes);
	if (dialog.exec() == QDialog::Accepted) {
		const size_t phonesBefore = PhoneCamera::InUse().size();
		std::vector<OBSSource> withConsole;
		for (const SceneButtons::Item &item : otherScenes.List()) {
			/* The video of the countdown has its own sound. */
			if (!Countdown::IsCountdown(item.scene)) {
				withConsole.push_back(item.scene);
			}
		}
		scenes.SetUp(dialog.Address(), dialog.SelectedCameras(), withConsole);
		WorshipScenes::SetSoundDelay(dialog.SoundDelay());
		if (PhoneCamera::InUse().size() > phonesBefore) {
			ConnectPhone();
		}
	}
}

void WorshipDock::ConnectPhone()
{
	PhoneDialog(this).exec();
}

void WorshipDock::ShowNumber(int number)
{
	const int moments = (int)allMoments.size();
	if (number > moments) {
		sceneButtons->ShowNumber(number - moments - 1);
	} else if (number > 0 && scenes.Exists()) {
		Show((Moment)(number - 1));
	}
}

} // namespace JCStream
