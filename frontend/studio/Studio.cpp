#include "Studio.hpp"
#include "Card.hpp"
#include "CardLayout.hpp"
#include "ConnectionPages.hpp"
#include "Look.hpp"
#include "PlatformDialog.hpp"
#include "PlatformsPanel.hpp"
#include "ReviewDialog.hpp"
#include "ScenesPanel.hpp"
#include "SoundPanel.hpp"
#include "Stage.hpp"
#include "Thumbnails.hpp"

#include <audio/MasterAudio.hpp>
#include <multistream/DelayMenu.hpp>
#include <multistream/MultistreamDock.hpp>
#include <multistream/MultistreamEngine.hpp>
#include <multistream/Rehearsal.hpp>
#include <multistream/VerticalDock.hpp>
#include <widgets/OBSBasic.hpp>
#include <worship/Countdown.hpp>
#include <worship/OverlaysDock.hpp>
#include <worship/SceneButtonsPanel.hpp>
#include <worship/WorshipDock.hpp>

#include <qt-wrappers.hpp>
#include <util/platform.h>

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cstring>
#include <functional>

#include "moc_Studio.cpp"

extern bool restart;

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <QWindow>

/* TEMPORAL: qué widgets tienen ventana propia y dónde. */
void JCVolcar(QWidget *main)
{
	blog(LOG_INFO, "VOLCADO ------");
	for (QWidget *w : main->findChildren<QWidget *>()) {
		if (w->isWindow() || !w->windowHandle()) {
			continue;
		}
		const QPoint p = w->mapTo(main, QPoint());
		const QRect g = w->windowHandle()->geometry();
		QWidget *np = w->nativeParentWidget();
		long long real = 0, parent = 0;
		int rx = 0, ry = 0;
#ifdef _WIN32
		HWND h = (HWND)w->internalWinId();
		real = (long long)GetParent(h);
		parent = (long long)(np ? np->internalWinId() : 0);
		RECT r;
		GetWindowRect(h, &r);
		POINT o{r.left, r.top};
		ScreenToClient((HWND)main->internalWinId(), &o);
		rx = o.x;
		ry = o.y;
#endif
		blog(LOG_INFO, "VOLCADO %s/%s vis=%d en=%d,%d %dx%d ventana=%d,%d %dx%d real=%d,%d padreQt=%s %lld padreReal=%lld", w->metaObject()->className(),
		     QT_TO_UTF8(w->objectName()), w->isVisible(), p.x(), p.y(), w->width(), w->height(), g.x(), g.y(), g.width(), g.height(), rx, ry,
		     np ? np->metaObject()->className() : "-", parent, real);
	}
}

namespace JCStream {

namespace {

constexpr const char *section = "JCStudio";
constexpr const char *classicKey = "Classic";

constexpr int sidebarWidth = 182;
constexpr int sideWidth = 250;
constexpr int simpleBottomHeight = 206;
constexpr int completeBottomHeight = 220;
constexpr int spacing = 12;

constexpr int statusInterval = 1000;
constexpr int reviewInterval = 2000;
constexpr int diskEvery = 10;
constexpr int messageTime = 6000;

constexpr int fadeTime = 1000;
constexpr int blackTime = 2000;
constexpr const char *cutId = "cut_transition";
constexpr const char *fadeId = "fade_transition";
constexpr const char *blackId = "fade_to_color_transition";

QString FormatTime(qint64 seconds)
{
	return QStringLiteral("%1:%2:%3")
		.arg(seconds / 3600)
		.arg(seconds / 60 % 60, 2, 10, QChar('0'))
		.arg(seconds % 60, 2, 10, QChar('0'));
}

QFrame *PanelWith(QWidget *parent, QWidget *content)
{
	QFrame *panel = Look::Panel(parent);
	auto layout = new QVBoxLayout(panel);
	layout->setContentsMargins(14, 10, 12, 10);
	content->setParent(panel);
	layout->addWidget(content);
	return panel;
}

/** A page with cards of scenes and a button to add another one. */
QWidget *ScenesPage(QWidget *parent, const char *title, const char *help, const char *add, const char *emptyText,
		    QLabel **state,
		    const std::function<SceneButtonsPanel *(QWidget *, QLayout *)> &create, SceneButtonsPanel *&panel)
{
	auto page = new QWidget(parent);
	auto grid = new QWidget(page);
	auto cards = new CardLayout(grid, 142, 5);
	panel = create(page, cards);

	QPushButton *button = panel->AddButton();
	Look::SetKind(button, "small");
	button->setIcon(Look::TextIcon("plus"));
	button->setIconSize(Look::iconWithText);
	button->setText(QTStr(add));
	button->setToolTip(QString());

	auto header = new QHBoxLayout;
	header->setSpacing(10);
	header->addWidget(Look::Label(page, "title", QTStr(title)));
	QLabel *hint = Look::Label(page, "muted", QTStr(help));
	header->addWidget(hint);
	if (state) {
		*state = Look::Label(page, "good");
		header->addWidget(*state);
	}
	header->addStretch();
	header->addWidget(button);

	auto scroll = new QScrollArea(page);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(grid);

	auto empty = Look::Label(page, "text", QTStr(emptyText));
	empty->setWordWrap(true);
	const auto update = [panel, empty]() { empty->setVisible(panel->IsEmpty()); };
	QObject::connect(panel, &SceneButtonsPanel::Rebuilt, empty, update);
	update();

	auto layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(8);
	layout->addLayout(header);
	layout->addWidget(empty);
	layout->addWidget(scroll, 1);
	return page;
}

} // namespace

bool Studio::IsEnabled()
{
	return !config_get_bool(App()->GetUserConfig(), section, classicKey);
}

void Studio::SetClassic(bool classic)
{
	config_set_bool(App()->GetUserConfig(), section, classicKey, classic);
}

const char *Studio::DockStateKey()
{
	/* Each interface remembers its own docks. */
	return IsEnabled() ? "StudioDockState" : "DockState";
}

void Studio::Choose(OBSBasic *main, bool classic)
{
	const auto answer = OBSMessageBox::question(main, QTStr("JCStream.Studio.Classic"),
						    QTStr(classic ? "JCStream.Studio.Classic.Ask"
								  : "JCStream.Studio.New.Ask"));
	if (answer != QMessageBox::Yes) {
		return;
	}
	/* Saved at the end, because closing can be cancelled and the docks are saved with the old one. */
	main->classicInterface = classic;
	restart = true;
	main->close();
}

Studio::Studio(OBSBasic *main_, MultistreamEngine *engine_, MasterAudio *master_, MultistreamDock *multistream_)
	: QWidget(main_->ui->centralwidget),
	  main(main_),
	  engine(engine_),
	  master(master_),
	  multistream(multistream_)
{
	setObjectName("studio");
	/* Otherwise the first button would have it when the window opens. */
	setFocusPolicy(Qt::StrongFocus);
	setFocus();
	setAttribute(Qt::WA_StyledBackground);
	Look::Apply(this);

	worship = new WorshipDock(this, true);
	overlays = new OverlaysDock(this, true);
	vertical = new VerticalDock(this, engine, true);
	sound = new SoundPanel(this, master);

	middle = new QWidget(this);
	stage = new Stage(middle, main->ui->canvasEditor, vertical);
	actions = CreateActions();
	pagePanel = Look::Panel(middle);
	CreatePages();

	auto platforms = new PlatformsPanel(this, engine);
	connect(platforms, &PlatformsPanel::EditRequested, this, &Studio::EditPlatform);
	side = new QWidget(middle);
	sideLayout = new QVBoxLayout(side);
	sideLayout->setContentsMargins(0, 0, 0, 0);
	sideLayout->setSpacing(spacing);
	sideLayout->addWidget(PanelWith(side, platforms), 1);
	sideLayout->addWidget(PanelWith(side, sound), 1);

	bottomRow = new QHBoxLayout;
	bottomRow->setSpacing(spacing);
	bottomRow->addWidget(pagePanel, 1);

	auto column = new QVBoxLayout;
	column->setSpacing(10);
	column->addWidget(stage);
	column->addWidget(main->ui->contextContainer);
	column->addWidget(actions);
	column->addLayout(bottomRow, 1);

	middleRow = new QHBoxLayout(middle);
	middleRow->setContentsMargins(0, 0, 0, 0);
	middleRow->setSpacing(spacing);
	middleRow->addLayout(column, 1);
	middleRow->addWidget(side);

	auto right = new QVBoxLayout;
	right->setContentsMargins(14, 0, 14, 10);
	right->setSpacing(4);
	right->addWidget(CreateTopBar());
	right->addWidget(main->rehearsalBanner);
	right->addWidget(middle, 1);

	auto top = new QHBoxLayout;
	top->setSpacing(0);
	top->addWidget(CreateSidebar());
	top->addLayout(right, 1);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	layout->addLayout(top, 1);
	layout->addWidget(CreateFooter());

	QBoxLayout *outside = main->ui->verticalLayout;
	outside->setContentsMargins(0, 0, 0, 0);
	outside->addWidget(this, 1);

	HideClassicParts();
	CreateShortcuts();

	connect(worship, &WorshipDock::CountdownChanged, this, [this](const QString &text, bool good) {
		countdownText = text;
		countdownState->setText(text);
		Look::SetKind(countdownState, good ? "good" : "warn");
		UpdateSceneNames();
	});
	const auto updateVertical = [this]() {
		const Framing framing = engine->GetFraming();
		stage->SetVerticalText(QTStr(framing == Framing::Follow ? "JCStream.Studio.Vertical.Follow"
					     : framing == Framing::Fit  ? "JCStream.Studio.Vertical.Fit"
									: "JCStream.Studio.Vertical"));
	};
	connect(engine, &MultistreamEngine::FramingChanged, this, updateVertical);
	updateVertical();

	if (qEnvironmentVariableIsSet("JC_VOLCADO")) { /* TEMPORAL */
		JCVolcar(main);
		auto timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this]() { JCVolcar(main); });
		timer->start(5000);
	}

	connect(engine, &MultistreamEngine::StatusChanged, this, &Studio::UpdateStatus);
	connect(engine, &MultistreamEngine::DestinationsChanged, this, &Studio::UpdateReview);
	connect(&engine->GetRehearsal(), &Rehearsal::Changed, this, &Studio::UpdateStatus);
	connect(main->ui->statusbar, &OBSBasicStatusBar::MessageShown, this, &Studio::ShowMessage);
	connect(&statusTimer, &QTimer::timeout, this, &Studio::UpdateStatus);
	statusTimer.start(statusInterval);
	connect(&reviewTimer, &QTimer::timeout, this, &Studio::UpdateReview);
	reviewTimer.start(reviewInterval);
	messageTimer.setSingleShot(true);
	connect(&messageTimer, &QTimer::timeout, message, &QLabel::clear);

	obs_frontend_add_event_callback(FrontendEvent, this);

	Open(Page::Moments);
	UpdateMode();
	scenes->Rebuild();
	UpdateStatus();
	UpdateReview();
	UpdateRecord();
}

Studio::~Studio()
{
	obs_frontend_remove_event_callback(FrontendEvent, this);

	stage->SetProgram(nullptr, nullptr);
	QBoxLayout *outside = main->ui->verticalLayout;
	outside->removeWidget(this);
	outside->addWidget(main->ui->canvasEditor);
	outside->addWidget(main->ui->contextContainer);
	for (const Borrowed &item : borrowed) {
		if (item.dock && item.widget) {
			item.dock->setWidget(item.widget);
		}
	}
	/* It is in the layout of OBS, and OBS deletes it. */
	if (main->programWidget) {
		main->ui->previewLayout->addWidget(main->programWidget);
	}
	if (main->rehearsalBanner) {
		main->rehearsalBanner->setParent(main->ui->centralwidget);
	}
	Thumbnails::Close();
}

QWidget *Studio::CreateSidebar()
{
	auto sidebar = new QFrame(this);
	sidebar->setObjectName("studioSide");
	sidebar->setFixedWidth(sidebarWidth);

	auto logo = new QLabel(sidebar);
	logo->setPixmap(Look::Pixmap("jc", Look::text, 28, devicePixelRatioF()));
	auto brand = new QHBoxLayout;
	brand->setContentsMargins(8, 4, 8, 12);
	brand->setSpacing(10);
	brand->addWidget(logo);
	brand->addWidget(Look::Label(sidebar, "big", "JC Stream"), 1);

	auto layout = new QVBoxLayout(sidebar);
	layout->setContentsMargins(10, 12, 10, 8);
	layout->setSpacing(2);
	layout->addLayout(brand);

	pagesGroup = new QButtonGroup(this);
	const auto addPage = [&](Page page, const char *icon, const QString &text) {
		auto button = Look::Button(sidebar, "nav", text);
		button->setIcon(Look::TextIcon(icon, Look::muted, Look::gold));
		button->setIconSize(QSize(24, 18));
		button->setCheckable(true);
		connect(button, &QPushButton::clicked, this, [this, page]() { Open(page); });
		pagesGroup->addButton(button);
		navigation[page] = button;
		layout->addWidget(button);
	};
	addPage(Page::Moments, "layout-grid", QTStr("JCStream.Studio.Nav.Moments"));
	addPage(Page::Overlays, "captions", QTStr("JCStream.Overlays"));
	addPage(Page::Countdown, "timer", QTStr("JCStream.Countdown"));
	addPage(Page::Ready, "image", QTStr("JCStream.Studio.Ready"));
	auto connections = Look::Label(sidebar, "muted", QTStr("JCStream.Studio.Connections"));
	connections->setContentsMargins(10, 10, 0, 4);
	layout->addWidget(connections);
	addPage(Page::Cameras, "video", QTStr("JCStream.Studio.Cameras"));
	addPage(Page::Lyrics, "music", "JC Lyrics");
	addPage(Page::Sound, "audio-lines", QTStr("JCStream.Studio.Sound"));
	addPage(Page::Platforms, "share-2", QTStr("JCStream.Platforms"));
	layout->addStretch();

	const auto addAction = [&](const char *icon, const QString &text) {
		auto button = Look::Button(sidebar, "nav", text);
		button->setIcon(Look::TextIcon(icon, Look::muted));
		button->setIconSize(QSize(24, 18));
		layout->addWidget(button);
		return button;
	};
	QPushButton *settings = addAction("sliders-horizontal", QTStr("Settings"));
	connect(settings, &QPushButton::clicked, main, &OBSBasic::on_action_Settings_triggered);

	/* The menus of OBS, for everything that does not have a place in this window. */
	QPushButton *more = addAction("menu", QTStr("JCStream.Studio.More"));
	/* It belongs to the window, because one of its options closes this. */
	auto moreMenu = new QMenu(main);
	connect(this, &QObject::destroyed, moreMenu, &QObject::deleteLater);
	connect(more, &QPushButton::clicked, this, [this, more, moreMenu]() {
		moreMenu->clear();
		for (QAction *action : main->ui->menubar->actions()) {
			moreMenu->addAction(action);
		}
		moreMenu->popup(more->mapToGlobal(QPoint(more->width(), more->height() - moreMenu->sizeHint().height())));
	});

	QPushButton *help = addAction("circle-help", QTStr("JCStream.Studio.Help"));
	connect(help, &QPushButton::clicked, this, [this, help]() {
		QMenu *menu = main->ui->menuBasic_MainMenu_Help;
		menu->popup(help->mapToGlobal(QPoint(help->width(), help->height() - menu->sizeHint().height())));
	});
	return sidebar;
}

QWidget *Studio::CreateTopBar()
{
	auto bar = new QWidget(this);
	bar->setFixedHeight(54);

	collection = Look::Button(bar, "name", QString(), "chevron-down");
	collection->setLayoutDirection(Qt::RightToLeft);
	collection->setToolTip(QTStr("JCStream.Studio.Collection.Help"));
	connect(collection, &QPushButton::clicked, this, [this]() {
		main->ui->sceneCollectionMenu->popup(collection->mapToGlobal(QPoint(0, collection->height())));
	});

	auto modes = new QFrame(bar);
	modes->setObjectName("modes");
	modes->setFixedHeight(36);
	simpleMode = Look::Button(modes, "mode", QTStr("JCStream.Studio.Simple"));
	completeMode = Look::Button(modes, "mode", QTStr("JCStream.Studio.Complete"));
	simpleMode->setToolTip(QTStr("JCStream.Studio.Simple.Help"));
	completeMode->setToolTip(QTStr("JCStream.Studio.Complete.Help"));
	auto group = new QButtonGroup(this);
	auto modesLayout = new QHBoxLayout(modes);
	modesLayout->setContentsMargins(3, 3, 3, 3);
	modesLayout->setSpacing(0);
	for (QPushButton *button : {simpleMode, completeMode}) {
		button->setCheckable(true);
		group->addButton(button);
		modesLayout->addWidget(button);
	}
	connect(simpleMode, &QPushButton::clicked, this, [this]() { main->SetPreviewProgramMode(false); });
	connect(completeMode, &QPushButton::clicked, this, [this]() { main->SetPreviewProgramMode(true); });

	review = Look::Button(bar, "ready", QStringLiteral(""), "circle-check");
	connect(review, &QPushButton::clicked, this, &Studio::OpenReview);

	live = Look::Button(bar, "live", QString());
	live->setEnabled(false);
	rehearse = Look::Button(bar, "line", QTStr("JCStream.Studio.Rehearse"), "flask-conical");
	rehearse->setToolTip("<p>" + QTStr("JCStream.Rehearsal.Help") + "</p>");
	connect(rehearse, &QPushButton::clicked, multistream, &MultistreamDock::StartOrStopRehearsal);
	record = Look::Button(bar, "line", "", "circle-dot");
	connect(record, &QPushButton::clicked, main, &OBSBasic::RecordActionTriggered);
	stream = Look::Button(bar, "gold", "", "radio");
	connect(stream, &QPushButton::clicked, this, &Studio::StartOrStop);

	auto layout = new QHBoxLayout(bar);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(10);
	layout->addWidget(collection);
	layout->addWidget(modes);
	layout->addWidget(review);
	layout->addStretch();
	layout->addWidget(live);
	layout->addWidget(rehearse);
	layout->addWidget(record);
	layout->addWidget(stream);
	return bar;
}

QWidget *Studio::CreateActions()
{
	auto row = new QWidget(middle);
	const auto add = [row](const char *icon, const char *text, const char *key) {
		QString label = QTStr(text);
		if (key) {
			label += QStringLiteral("   %1").arg(key);
		}
		return Look::Button(row, "line", label, icon);
	};
	waiting = add("pause", "JCStream.Studio.Waiting", "E");
	waiting->setToolTip(QTStr("JCStream.Studio.Waiting.Help"));
	waiting->setCheckable(true);
	connect(waiting, &QPushButton::clicked, this, &Studio::ToggleWaiting);
	mute = add("volume-x", "JCStream.Studio.Silence", "S");
	mute->setToolTip(QTStr("JCStream.Studio.Silence.Help"));
	mute->setCheckable(true);
	connect(mute, &QPushButton::clicked, this, &Studio::ToggleMute);
	QPushButton *clear = add("captions-off", "JCStream.Studio.ClearOverlays", "G");
	connect(clear, &QPushButton::clicked, overlays, &OverlaysDock::HideAll);
	arrange = add("layout-template", "JCStream.Studio.Arrange", nullptr);
	arrange->setToolTip(QTStr("JCStream.Studio.Arrange.Help"));
	arrange->setCheckable(true);
	connect(arrange, &QPushButton::clicked, this, &Studio::SetArranging);

	auto layout = new QHBoxLayout(row);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(8);
	layout->addStretch();
	for (QPushButton *button : {waiting, mute, clear, arrange}) {
		layout->addWidget(button);
	}
	layout->addStretch();
	return row;
}

QWidget *Studio::Borrow(QDockWidget *dock)
{
	QWidget *widget = dock->widget();
	borrowed.push_back({dock, widget});
	return widget;
}

void Studio::CreatePages()
{
	pages = new QStackedWidget(pagePanel);
	auto layout = new QVBoxLayout(pagePanel);
	layout->setContentsMargins(14, 10, 12, 10);
	layout->addWidget(pages);

	/* In the order of Page. */
	scenes = new ScenesPanel(pages);
	scenes->setFixedWidth(200);
	connect(scenes, &ScenesPanel::AddRequested, main, &OBSBasic::on_actionAddScene_triggered);
	connect(scenes, &ScenesPanel::MenuRequested, this, &Studio::ShowSceneMenu);

	contentTitle = Look::Label(pages, "title");
	contentTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto addSource = Look::Button(pages, "small", QTStr("JCStream.Studio.Add"), "plus");
	connect(addSource, &QPushButton::clicked, main, &OBSBasic::on_actionAddSource_triggered);
	auto contentHeader = new QHBoxLayout;
	contentHeader->addWidget(contentTitle, 1);
	contentHeader->addWidget(addSource);
	auto content = new QVBoxLayout;
	content->setSpacing(6);
	content->addLayout(contentHeader);
	content->addWidget(Borrow(main->ui->sourcesDock), 1);

	auto completePage = new QWidget(pages);
	auto completeLayout = new QHBoxLayout(completePage);
	completeLayout->setContentsMargins(0, 0, 0, 0);
	completeLayout->setSpacing(16);
	completeLayout->addWidget(scenes);
	completeLayout->addLayout(content, 1);

	momentsStack = new QStackedWidget(pages);
	momentsStack->addWidget(worship);
	momentsStack->addWidget(completePage);
	pages->addWidget(momentsStack);

	pages->addWidget(overlays);

	const auto create = [this](SceneButtonsPanel::Show show) {
		return [this, show](QWidget *parent, QLayout *list) {
			return new SceneButtonsPanel(parent, &worship->Scenes(), worship->OtherScenes(), show, list);
		};
	};
	pages->addWidget(ScenesPage(pages, "JCStream.Countdown", "JCStream.Studio.Countdown.Help",
				    "JCStream.Studio.Countdown.Add", "JCStream.Studio.Countdown.Empty", &countdownState,
				    create(SceneButtonsPanel::Show::Countdowns), countdowns));
	pages->addWidget(ScenesPage(pages, "JCStream.Studio.Ready", "JCStream.Studio.Ready.Help",
				    "JCStream.Studio.Add", "JCStream.Studio.Ready.Empty", nullptr, create(SceneButtonsPanel::Show::Ready), ready));
	pages->addWidget(new CamerasPage(pages, worship));
	pages->addWidget(new LyricsPage(pages, worship));

	auto soundPage = new QWidget(pages);
	auto soundLayout = new QHBoxLayout(soundPage);
	soundLayout->setContentsMargins(0, 0, 0, 0);
	soundLayout->setSpacing(16);
	soundLayout->addWidget(Borrow(main->ui->mixerDock), 3);
	soundLayout->addWidget(Borrow(main->masterDock), 1);
	pages->addWidget(soundPage);

	multistream->UseInStudio();
	pages->addWidget(Borrow(main->multistreamDock));
}

QWidget *Studio::CreateSendPanel()
{
	auto panel = new QWidget(stage);
	auto send = Look::Button(panel, "send", QTStr("JCStream.Studio.Send"), "arrow-right");
	send->setIconSize(QSize(20, 20));
	send->setToolTip(QTStr("JCStream.Studio.Send.Help"));
	connect(send, &QPushButton::clicked, main, &OBSBasic::TransitionClicked);

	cut = Look::Button(panel, "line", QTStr("JCStream.Studio.Cut"));
	connect(cut, &QPushButton::clicked, this, [this]() { ChooseTransition(cutId, 0); });
	fade = Look::Button(panel, "line", QString());
	connect(fade, &QPushButton::clicked, this, [this]() { ChooseTransition(fadeId, fadeTime); });
	black = Look::Button(panel, "line", QString());
	connect(black, &QPushButton::clicked, this, [this]() { ChooseTransition(blackId, blackTime); });

	auto layout = new QVBoxLayout(panel);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(7);
	layout->addWidget(send);
	for (QPushButton *button : {cut, fade, black}) {
		button->setCheckable(true);
		layout->addWidget(button);
	}
	layout->addStretch();
	return panel;
}

QWidget *Studio::CreateFooter()
{
	auto footer = new QFrame(this);
	footer->setObjectName("studioFoot");
	footer->setFixedHeight(30);

	health = Look::Label(footer, "good");
	processor = Look::Label(footer, "muted");
	internet = Look::Label(footer, "muted");
	disk = Look::Label(footer, "muted");
	message = Look::Label(footer, "text");
	message->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	delay = Look::Button(footer, "foot", QString());
	connect(delay, &QPushButton::clicked, this, [this]() {
		const QSize size = main->delayMenu->sizeHint();
		main->delayMenu->popup(delay->mapToGlobal(QPoint(delay->width() - size.width(), -size.height())));
	});

	auto layout = new QHBoxLayout(footer);
	layout->setContentsMargins(16, 0, 10, 0);
	layout->setSpacing(24);
	layout->addWidget(health);
	layout->addWidget(processor);
	layout->addWidget(internet);
	layout->addWidget(disk);
	layout->addWidget(message, 1);
	layout->addWidget(delay);
	return footer;
}

void Studio::CreateShortcuts()
{
	const auto add = [this](const QKeySequence &key, const std::function<void()> &action) {
		auto shortcut = new QShortcut(key, this);
		shortcut->setContext(Qt::WindowShortcut);
		shortcut->setAutoRepeat(false);
		connect(shortcut, &QShortcut::activated, this, action);
	};
	for (int number = 1; number <= 9; number++) {
		add(Qt::Key_0 + number, [this, number]() { worship->ShowNumber(number); });
	}
	add(Qt::Key_E, [this]() { ToggleWaiting(); });
	add(Qt::Key_S, [this]() { ToggleMute(); });
	add(Qt::Key_G, [this]() { overlays->HideAll(); });
}

void Studio::HideClassicParts()
{
#ifndef __APPLE__
	/* The shortcuts of the actions only work if something visible has them. */
	const std::function<void(const QList<QAction *> &)> keep = [&](const QList<QAction *> &list) {
		for (QAction *action : list) {
			if (action->menu()) {
				keep(action->menu()->actions());
			} else if (!action->shortcut().isEmpty()) {
				main->addAction(action);
			}
		}
	};
	keep(main->ui->menubar->actions());
	main->ui->menubar->hide();
#endif
	main->ui->statusbar->hide();
	main->ui->toggleStatusBar->setVisible(false);

	/* What they show is already in this window. */
	for (QDockWidget *dock :
	     {static_cast<QDockWidget *>(main->ui->sourcesDock), static_cast<QDockWidget *>(main->ui->mixerDock),
	      main->masterDock.data(), main->multistreamDock.data(), main->platformsDock.data(),
	      main->verticalDock.data(), main->worshipDock.data(), main->overlaysDock.data()}) {
		dock->hide();
		dock->toggleViewAction()->setVisible(false);
	}
}

void Studio::RestoreDocks()
{
	const char *saved = config_get_string(App()->GetUserConfig(), "BasicWindow", DockStateKey());
	if (!saved || !main->restoreState(QByteArray::fromBase64(QByteArray(saved)))) {
		ResetDocks();
	}
	for (const Borrowed &item : borrowed) {
		item.dock->hide();
	}
}

void Studio::ResetDocks()
{
	for (QDockWidget *dock : main->findChildren<QDockWidget *>()) {
		dock->hide();
	}
}

void Studio::Open(Page page)
{
	navigation.at(page)->setChecked(true);
	pages->setCurrentIndex((int)page);
}

void Studio::UpdateMode()
{
	complete = main->IsPreviewProgramMode();
	simpleMode->setChecked(!complete);
	completeMode->setChecked(complete);
	momentsStack->setCurrentIndex(complete ? 1 : 0);
	navigation.at(Page::Moments)->setText(QTStr(complete ? "JCStream.Studio.Scenes"
							     : "JCStream.Studio.Nav.Moments"));
	actions->setVisible(complete);

	if (complete && main->programWidget) {
		main->programOptions->hide();
		main->programWidget->setMinimumSize(0, 0);
		/* The stage gives the two pictures their size. */
		delete main->sizeObserver;
		for (QWidget *display : {static_cast<QWidget *>(main->ui->preview), static_cast<QWidget *>(main->program)}) {
			display->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
			display->parentWidget()->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
		}
		if (!sendPanel) {
			sendPanel = CreateSendPanel();
		}
		stage->SetProgram(main->programWidget, sendPanel);
	} else {
		stage->SetProgram(nullptr, nullptr);
		if (sendPanel) {
			sendPanel->hide();
		}
	}

	if (complete) {
		middleRow->removeWidget(side);
		bottomRow->addWidget(side);
		sideLayout->setDirection(QBoxLayout::RightToLeft);
		side->setFixedWidth(sideWidth * 2 + spacing);
	} else {
		bottomRow->removeWidget(side);
		middleRow->addWidget(side);
		sideLayout->setDirection(QBoxLayout::TopToBottom);
		side->setFixedWidth(sideWidth);
	}

	SetArranging(complete && arranging);
	UpdateTransition();
	UpdateSceneNames();
	scenes->UpdateCurrent();
	Arrange();
}

void Studio::SetArranging(bool on)
{
	arranging = on;
	arrange->setChecked(on);
	main->ui->preview->SetFrozen(!on);
	main->ui->previewXContainer->setVisible(on);
	main->ui->previewYScrollBar->setVisible(on);
	main->ui->contextContainer->setVisible(on);
	/* The margin is for the handles of what is at the edge. */
	main->previewEdge = on ? PREVIEW_EDGE_SIZE : 0;
	if (on) {
		main->UpdateContextBar(true);
	}
	obs_video_info info;
	if (obs_get_video_info(&info)) {
		main->ResizePreview(info.base_width, info.base_height);
	}
	Arrange();
}

void Studio::Arrange()
{
	const int width = middle->width() - (complete ? 0 : sideWidth + spacing);
	int others = complete ? completeBottomHeight : simpleBottomHeight;
	others += 10;
	if (complete) {
		others += actions->sizeHint().height() + 10;
	}
	if (arranging) {
		others += main->ui->contextContainer->sizeHint().height() + 10;
	}
	const int height = std::min(stage->HeightFor(width), middle->height() - others);
	stage->setFixedHeight(std::max(height, 150));
}

void Studio::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	/* After the layout gives the middle its new size. */
	QMetaObject::invokeMethod(this, &Studio::Arrange, Qt::QueuedConnection);
}

void Studio::UpdateTransition()
{
	if (!sendPanel) {
		return;
	}
	OBSSourceAutoRelease transition = obs_frontend_get_current_transition();
	const QString id = transition ? QT_UTF8(obs_source_get_unversioned_id(transition)) : QString();
	const int duration = obs_frontend_get_transition_duration();
	const auto describe = [&](QPushButton *button, const char *name, const char *buttonId, int normal) {
		const bool chosen = id == buttonId;
		button->setChecked(chosen);
		const double seconds = (chosen ? duration : normal) / 1000.0;
		button->setText(QStringLiteral("%1  %2 s").arg(QTStr(name), QString::number(seconds, 'g', 2)));
	};
	cut->setChecked(id == cutId);
	describe(fade, "JCStream.Studio.Fade", fadeId, fadeTime);
	describe(black, "JCStream.Studio.Black", blackId, blackTime);
}

void Studio::ChooseTransition(const char *id, int milliseconds)
{
	OBSSourceAutoRelease current = obs_frontend_get_current_transition();
	if (!current || strcmp(obs_source_get_unversioned_id(current), id) != 0) {
		OBSSource found;
		for (const auto &[uuid, transition] : main->transitions) {
			if (strcmp(obs_source_get_unversioned_id(transition), id) == 0) {
				found = transition;
				break;
			}
		}
		if (!found) {
			/* OBS only adds by itself the ones that have nothing to configure. */
			const QString name = QTStr("JCStream.Studio.Black");
			OBSSourceAutoRelease created = obs_source_create_private(id, QT_TO_UTF8(name), nullptr);
			if (!created) {
				return;
			}
			const std::string uuid = obs_source_get_uuid(created);
			main->InitTransition(created);
			main->transitions.insert({uuid, OBSSource(created)});
			main->transitionNameToUuids.insert({obs_source_get_name(created), uuid});
			main->transitionUuids.push_back(uuid);
			emit main->TransitionAdded(name, QString::fromStdString(uuid));
			main->OnEvent(OBS_FRONTEND_EVENT_TRANSITION_LIST_CHANGED);
			found = created.Get();
		}
		obs_frontend_set_current_transition(found);
		if (milliseconds) {
			obs_frontend_set_transition_duration(milliseconds);
		}
	}
	UpdateTransition();
}

void Studio::UpdateSceneNames()
{
	const auto label = [](obs_source_t *scene) {
		const QString text = scene ? SceneButtons::Label(scene) : QString();
		return !text.isEmpty() ? text : scene ? QT_UTF8(obs_source_get_name(scene)) : QString();
	};
	OBSSourceAutoRelease program = obs_frontend_get_current_scene();
	if (complete) {
		OBSSourceAutoRelease preview = obs_frontend_get_current_preview_scene();
		stage->SetSceneNames(label(preview), countdownText.isEmpty() ? label(program) : countdownText);
		contentTitle->setText(QTStr("JCStream.Studio.Content").arg(label(preview)));
	} else {
		stage->SetSceneNames(countdownText.isEmpty() ? label(program) : countdownText, QString());
	}

	const auto item = program ? SceneButtons::Find(QT_UTF8(obs_source_get_uuid(program))) : std::nullopt;
	waiting->setChecked(item && item->card && SceneButtons::Read(*item).design == "start");
	char *name = obs_frontend_get_current_scene_collection();
	collection->setText(QT_UTF8(name));
	bfree(name);
}

bool Studio::IsLive() const
{
	return engine->IsActive() || obs_frontend_streaming_active();
}

void Studio::UpdateStatus()
{
	const bool isLive = IsLive();
	const bool rehearsing = engine->IsRehearsing();
	int seconds = 0;
	int kbps = 0;
	bool reconnecting = false;
	bool anyLive = obs_frontend_streaming_active();
	QStringList failed;
	for (const Destination &destination : engine->Destinations()) {
		const Status status = engine->GetStatus(destination.id);
		seconds = std::max(seconds, status.seconds);
		kbps += status.kbps;
		anyLive |= status.state == State::Live;
		reconnecting |= status.state == State::Reconnecting;
		if (status.state == State::Error) {
			failed.append(destination.name);
		}
	}

	live->setVisible(isLive);
	live->setText(anyLive || seconds > 0 ? QTStr("JCStream.Studio.LiveFor").arg(FormatTime(seconds))
					     : QTStr("JCStream.Platforms.Connecting"));
	stage->SetLive(isLive);
	Card::SetLive(isLive);

	/* The banner has the button that ends it. */
	rehearse->setVisible(!isLive && !rehearsing);
	rehearse->setEnabled(!engine->GetRehearsal().IsStopping());
	stream->setVisible(!rehearsing);
	stream->setText(QTStr(engine->IsFinishing() ? "JCStream.Multistream.CutAll"
			      : isLive              ? "JCStream.Studio.Stop"
						    : "JCStream.Studio.Stream"));
	const char *kind = isLive ? "stop" : "gold";
	if (stream->property("kind").toString() != kind) {
		Look::SetKind(stream, kind);
		stream->setIcon(Look::TextIcon(isLive ? "square" : "radio", isLive ? QColor("#ffd9d4") : Look::onGold));
	}
	UpdateRecord();

	mute->setChecked(master->IsMuted());

	if (!failed.isEmpty()) {
		health->setText(QTStr("JCStream.Studio.Health.Failed").arg(failed.join(", ")));
		Look::SetKind(health, "bad");
	} else if (reconnecting) {
		health->setText(QTStr("JCStream.Studio.Platform.Reconnecting"));
		Look::SetKind(health, "warn");
	} else if (master->IsMuted()) {
		health->setText(QTStr("JCStream.Studio.Sound.Muted"));
		Look::SetKind(health, "warn");
	} else if (master->ShortTerm() <= -60.0) {
		health->setText(QTStr("JCStream.Studio.Health.NoSound"));
		Look::SetKind(health, "warn");
	} else {
		health->setText(QTStr("JCStream.Studio.Health.Good"));
		Look::SetKind(health, "good");
	}

	processor->setText(QTStr("JCStream.Studio.Processor").arg(qRound(main->GetCPUUsage())));
	internet->setText(kbps > 0 ? QTStr("JCStream.Studio.Upload").arg(kbps / 1000.0, 0, 'f', 1)
				   : QTStr("JCStream.Studio.Upload.None"));
	if (diskCountdown-- <= 0) {
		diskCountdown = diskEvery;
		const char *path = main->GetCurrentOutputPath();
		const uint64_t free = path ? os_get_free_disk_space(path) : 0;
		disk->setText(QTStr("JCStream.Studio.Disk").arg(free / (1024 * 1024 * 1024)));
		disk->setVisible(free > 0);
	}
	const int delaySeconds = MultistreamEngine::ConfiguredDelay();
	delay->setText(delaySeconds ? QTStr("JCStream.Delay.Title").arg(delaySeconds) : QTStr("JCStream.Studio.Delay.None"));
}

void Studio::UpdateRecord()
{
	const bool recording = obs_frontend_recording_active();
	record->setText(recording ? QTStr("JCStream.Studio.Recording").arg(FormatTime(recordTime.elapsed() / 1000))
				  : QTStr("JCStream.Studio.Record"));
}

void Studio::ShowMessage(const QString &text)
{
	message->setText(text);
	messageTimer.start(messageTime);
}

std::vector<ReviewItem> Studio::Check() const
{
	return Review(worship->Scenes(), *engine, *master);
}

void Studio::UpdateReview()
{
	const std::vector<ReviewItem> items = Check();
	const int found = (int)std::count_if(items.begin(), items.end(), [](const ReviewItem &item) {
		return !item.good;
	});
	if (found == problems && !review->text().isEmpty()) {
		return;
	}
	problems = found;
	review->setText(found == 0   ? QTStr("JCStream.Studio.AllReady")
			: found == 1 ? QTStr("JCStream.Studio.ReviewOne")
				     : QTStr("JCStream.Studio.ReviewMany").arg(found));
	Look::SetKind(review, found ? "check" : "ready");
	review->setIcon(Look::TextIcon(found ? "circle-alert" : "circle-check", found ? Look::warning : Look::good));
}

void Studio::OpenReview()
{
	ReviewDialog dialog(this, [this]() { return Check(); }, NeededKbps(*engine), IsLive() || engine->IsRehearsing());
	switch (dialog.exec()) {
	case ReviewDialog::Stream:
		/* The person already saw which ones have no key. */
		multistream->StartOrStopAll(false);
		break;
	case ReviewDialog::Rehearse:
		multistream->StartOrStopRehearsal();
		break;
	case ReviewDialog::Fixing:
		Fix(dialog.Chosen());
		break;
	default:
		break;
	}
	UpdateReview();
}

void Studio::Fix(const ReviewItem &item)
{
	switch (item.fix) {
	case ReviewItem::Fix::Scenes:
		Open(Page::Moments);
		if (WorshipScenes::Supported()) {
			worship->SetUp();
		}
		break;
	case ReviewItem::Fix::Cameras:
		Open(Page::Cameras);
		break;
	case ReviewItem::Fix::Lyrics:
		Open(Page::Lyrics);
		break;
	case ReviewItem::Fix::Sound:
		Open(Page::Sound);
		break;
	case ReviewItem::Fix::Unmute:
		master->SetMuted(false);
		UpdateStatus();
		break;
	case ReviewItem::Fix::Platform:
		EditPlatform(item.platform, item.destination);
		break;
	case ReviewItem::Fix::None:
		break;
	}
}

void Studio::StartOrStop()
{
	if (IsLive() && !engine->IsFinishing() &&
	    OBSMessageBox::question(this, QTStr("JCStream.Studio.Stop"), QTStr("JCStream.Studio.Stop.Sure"),
				    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
		return;
	}
	if (obs_frontend_streaming_active()) {
		obs_frontend_streaming_stop();
	}
	if (engine->IsActive()) {
		multistream->StartOrStopAll();
		return;
	}
	UpdateReview();
	if (problems) {
		OpenReview();
	} else {
		multistream->StartOrStopAll();
	}
}

void Studio::PutOnAir(obs_source_t *scene)
{
	if (complete) {
		main->TransitionToScene(OBSSource(scene));
	} else {
		obs_frontend_set_current_scene(scene);
	}
}

void Studio::ToggleWaiting()
{
	OBSSourceAutoRelease current = obs_frontend_get_current_scene();
	const QString currentId = current ? QT_UTF8(obs_source_get_uuid(current)) : QString();

	const auto find = [this]() -> OBSSource {
		for (const SceneButtons::Item &item : worship->OtherScenes().List()) {
			if (item.card && SceneButtons::Read(item).design == "start") {
				return item.scene;
			}
		}
		return nullptr;
	};
	OBSSource scene = find();
	if (!scene) {
		worship->OtherScenes().Add({FindReadySceneDesign("start")});
		scene = find();
	}

	if (scene && currentId == obs_source_get_uuid(scene)) {
		OBSSourceAutoRelease before = obs_get_source_by_uuid(QT_TO_UTF8(beforeWaiting));
		if (before) {
			PutOnAir(before);
		}
	} else if (scene) {
		beforeWaiting = currentId;
		PutOnAir(scene);
	}
	UpdateSceneNames();
}

void Studio::ToggleMute()
{
	master->SetMuted(!master->IsMuted());
	UpdateStatus();
	UpdateReview();
}

void Studio::EditPlatform(const QString &platform, const QString &destination)
{
	if (!engine->IsRehearsing()) {
		PlatformDialog(this, engine, platform, destination).exec();
	}
}

void Studio::ShowSceneMenu(const QString &name)
{
	/* The menu of OBS works on the scene that is selected in its list. */
	const auto items = main->ui->scenes->findItems(name, Qt::MatchExactly);
	if (!items.isEmpty()) {
		main->ui->scenes->setCurrentItem(items.first());
		main->on_scenes_customContextMenuRequested(
			main->ui->scenes->visualItemRect(items.first()).center());
	}
}

void Studio::FrontendEvent(enum obs_frontend_event event, void *data)
{
	static_cast<Studio *>(data)->HandleEvent(event);
}

void Studio::HandleEvent(enum obs_frontend_event event)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
	case OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED:
		UpdateSceneNames();
		scenes->UpdateCurrent();
		break;
	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_RENAMED:
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		scenes->Rebuild();
		UpdateSceneNames();
		UpdateTransition();
		break;
	case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED:
	case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED:
		UpdateMode();
		break;
	case OBS_FRONTEND_EVENT_TRANSITION_CHANGED:
	case OBS_FRONTEND_EVENT_TRANSITION_DURATION_CHANGED:
		UpdateTransition();
		break;
	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
		recordTime.start();
		UpdateRecord();
		break;
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
		UpdateRecord();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
		sound->Clear();
		break;
	default:
		break;
	}
}

} // namespace JCStream
