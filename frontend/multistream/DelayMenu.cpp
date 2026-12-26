#include "DelayMenu.hpp"
#include "MultistreamEngine.hpp"

#include <OBSApp.hpp>

#include <obs-frontend-api.h>
#include <qt-wrappers.hpp>

#include <QActionGroup>
#include <QInputDialog>

#include "moc_DelayMenu.cpp"

namespace JCStream {

namespace {

constexpr int presets[] = {0, 5, 10, 20, 30, 60};
/* The same limit as in the advanced settings. */
constexpr int maxSeconds = 1800;

QString DescribeDelay(int seconds)
{
	return seconds ? QTStr("JCStream.Delay.Seconds").arg(seconds) : QTStr("JCStream.Delay.None");
}

} // namespace

DelayMenu::DelayMenu(QWidget *parent, MultistreamEngine *engine_)
	: QMenu(parent),
	  engine(engine_),
	  choices(new QActionGroup(this))
{
	addAction(QTStr("JCStream.Delay.Help"))->setEnabled(false);
	addSeparator();

	for (int seconds : presets) {
		QAction *action = addAction(DescribeDelay(seconds));
		action->setCheckable(true);
		action->setData(seconds);
		choices->addAction(action);
		connect(action, &QAction::triggered, this, [this, seconds]() { Choose(seconds); });
	}

	other = addAction(QString());
	other->setCheckable(true);
	choices->addAction(other);
	connect(other, &QAction::triggered, this, &DelayMenu::ChooseOther);

	addSeparator();
	locked = addAction(QTStr("JCStream.Delay.Locked"));
	locked->setEnabled(false);

	connect(this, &QMenu::aboutToShow, this, &DelayMenu::Update);
	UpdateTitle();
}

void DelayMenu::UpdateTitle()
{
	const int seconds = MultistreamEngine::ConfiguredDelay();
	setTitle(seconds ? QTStr("JCStream.Delay.Title").arg(seconds) : QTStr("JCStream.Delay"));
}

void DelayMenu::Update()
{
	const int seconds = MultistreamEngine::ConfiguredDelay();
	bool isPreset = false;
	for (QAction *action : choices->actions()) {
		if (action != other && action->data().toInt() == seconds) {
			action->setChecked(true);
			isPreset = true;
		}
	}
	if (!isPreset) {
		other->setChecked(true);
	}
	other->setText(isPreset ? QTStr("JCStream.Delay.Other")
				: QTStr("JCStream.Delay.OtherCurrent").arg(DescribeDelay(seconds)));

	/* An output takes its delay when it starts. */
	const bool active = engine->IsActive() || obs_frontend_streaming_active();
	choices->setEnabled(!active);
	locked->setVisible(active);
}

void DelayMenu::Choose(int seconds)
{
	config_t *config = obs_frontend_get_profile_config();
	config_set_bool(config, "Output", "DelayEnable", seconds > 0);
	if (seconds > 0) {
		config_set_int(config, "Output", "DelaySec", seconds);
	}
	if (config_save_safe(config, "tmp", nullptr) != CONFIG_SUCCESS) {
		blog(LOG_ERROR, "[multistream] Could not save the stream delay");
	}
	UpdateTitle();
}

void DelayMenu::ChooseOther()
{
	const int seconds = MultistreamEngine::ConfiguredDelay();
	bool accepted = false;
	const int chosen = QInputDialog::getInt(parentWidget(), QTStr("JCStream.Delay"), QTStr("JCStream.Delay.Ask"),
						seconds ? seconds : 20, 0, maxSeconds, 1, &accepted);
	if (accepted) {
		Choose(chosen);
	}
}

} // namespace JCStream
