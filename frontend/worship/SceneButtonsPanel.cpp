#include "SceneButtonsPanel.hpp"
#include "Countdown.hpp"
#include "CountdownDialog.hpp"
#include "ReadySceneDialog.hpp"
#include "ReadySceneGallery.hpp"
#include "SceneButton.hpp"
#include "SceneButtonDialog.hpp"
#include "WorshipScenes.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include "moc_SceneButtonsPanel.cpp"

namespace JCStream {

namespace {
/** The first numbers are for the moments of the service. */
constexpr int firstKey = (int)allMoments.size() + 1;
constexpr int lastKey = 9;
} // namespace

SceneButtonsPanel::SceneButtonsPanel(QWidget *parent, WorshipScenes *worship_, SceneButtons &scenes_, Show show_,
				     QLayout *list_)
	: QWidget(parent),
	  worship(worship_),
	  scenes(scenes_),
	  show(show_),
	  list(list_),
	  cards(list_ != nullptr)
{
	add = new QPushButton(QTStr("JCStream.Buttons.Add"), this);
	add->setToolTip(QTStr("JCStream.Buttons.Add.Tip"));
	switch (show) {
	case Show::Everything: {
		auto menu = new QMenu(add);
		menu->addAction(QTStr("JCStream.Buttons.Add.Ready"), this, &SceneButtonsPanel::AddReady);
		menu->addAction(QTStr("JCStream.Buttons.Add.Other"), this, &SceneButtonsPanel::AddOther);
		menu->addAction(QTStr("JCStream.Countdown.Add"), this, [this]() { SetUpCountdown(QString()); });
		add->setMenu(menu);
		break;
	}
	case Show::Countdowns:
		connect(add, &QPushButton::clicked, this, [this]() { SetUpCountdown(QString()); });
		break;
	case Show::Ready:
		connect(add, &QPushButton::clicked, this, &SceneButtonsPanel::AddReady);
		break;
	}

	if (cards) {
		hide();
	} else {
		list = new QVBoxLayout;
		list->setContentsMargins(0, 0, 0, 0);
		auto layout = new QVBoxLayout(this);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->addLayout(list);
		layout->addWidget(add);
	}

	connect(&scenes, &SceneButtons::ListChanged, this, &SceneButtonsPanel::RebuildList);
	connect(&scenes, &SceneButtons::CurrentChanged, this, &SceneButtonsPanel::UpdateCurrent);
	RebuildList();
}

void SceneButtonsPanel::RebuildList()
{
	for (const Row &row : rows) {
		list->removeWidget(row.button);
		row.button->hide();
		/* The change may come from the menu of the button. */
		row.button->deleteLater();
	}
	rows.clear();

	for (const SceneButtons::Item &item : scenes.List()) {
		if ((show == Show::Countdowns && !Countdown::IsCountdown(item.scene)) ||
		    (show == Show::Ready && !item.card)) {
			continue;
		}
		const QString uuid = item.Uuid();
		auto button = cards ? new SceneButton(list->parentWidget(), SceneButton::Style::SceneCard)
				    : new SceneButton(this);
		button->SetScene(uuid);
		const int key = firstKey + (int)rows.size();
		if (show == Show::Everything && key <= lastKey) {
			button->SetKey(key);
		}
		button->SetText(item.label);
		button->SetHelp(QTStr("JCStream.Buttons.Help"));
		connect(button, &SceneButton::Clicked, this, [this, uuid]() {
			if (const auto item = SceneButtons::Find(uuid)) {
				SceneButtons::Show(item->scene);
			}
			/* The click changes the button, even if the scene stays the same. */
			UpdateCurrent();
		});

		QMenu *menu = button->Menu();
		if (item.card) {
			menu->addAction(QTStr("JCStream.Ready.Edit.Action"), this, [this, uuid]() { Edit(uuid); });
		}
		if (Countdown::IsCountdown(item.scene)) {
			menu->addAction(QTStr("JCStream.Countdown.Edit"), this,
					[this, uuid]() { SetUpCountdown(uuid); });
		}
		menu->addAction(QTStr("JCStream.Buttons.Rename"), this, [this, uuid]() { Rename(uuid); });
		menu->addAction(QTStr("JCStream.Buttons.Remove"), this, [this, uuid]() { Remove(uuid); });

		list->addWidget(button);
		rows.push_back({uuid, button});
	}
	UpdateCurrent();
	emit Rebuilt();
}

void SceneButtonsPanel::ShowNumber(int index)
{
	if (index >= 0 && index < (int)rows.size()) {
		emit rows[index].button->Clicked();
	}
}

void SceneButtonsPanel::UpdateCurrent()
{
	OBSSourceAutoRelease current = obs_frontend_get_current_scene();
	const QString uuid = current ? QT_UTF8(obs_source_get_uuid(current)) : QString();
	for (const Row &row : rows) {
		row.button->SetOnAir(row.uuid == uuid);
	}
}

void SceneButtonsPanel::AddReady()
{
	ReadySceneGallery dialog(this);
	if (dialog.exec() == QDialog::Accepted) {
		scenes.Add(dialog.Selected());
	}
}

void SceneButtonsPanel::AddOther()
{
	SceneButtonDialog dialog(this, scenes.Available(), worship->AvailableCameras());
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}
	OBSSource scene = dialog.Scene();
	if (!scene) {
		scene = WorshipScenes::AddCameraScene(dialog.Label(), dialog.SelectedCamera());
	}
	if (scene) {
		scenes.SetLabel(scene, dialog.Label());
		scenes.SetInPanel(scene, true);
	}
}

void SceneButtonsPanel::SetUpCountdown(const QString &uuid)
{
	const auto item = SceneButtons::Find(uuid);
	/* A countdown does not lead to another one, nor to itself. */
	std::vector<SceneButtons::Item> targets;
	for (SceneButtons::Item &scene : SceneButtons::Everything()) {
		if (!Countdown::IsCountdown(scene.scene)) {
			targets.push_back(std::move(scene));
		}
	}
	QString selected;
	if (item) {
		OBSSource next = Countdown::Next(item->scene);
		selected = next ? QT_UTF8(obs_source_get_uuid(next)) : QStringLiteral("-");
	} else if (OBSSource welcome = worship->Find(Moment::Welcome)) {
		selected = QT_UTF8(obs_source_get_uuid(welcome));
	}

	CountdownDialog dialog(this, item ? item->label : QString(),
			       item ? Countdown::VideoPath(item->scene) : QString(), selected, std::move(targets),
			       worship->AvailableCameras());
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}
	OBSSource next = dialog.Next();
	if (!next) {
		const Camera &camera = dialog.SelectedCamera();
		next = WorshipScenes::AddCameraScene(camera.name, camera);
		if (!next) {
			return;
		}
		scenes.SetLabel(next, camera.name);
		scenes.SetInPanel(next, true);
	}

	OBSSource scene = item ? item->scene : Countdown::Add(dialog.Label(), dialog.Video(), next);
	if (!scene) {
		return;
	}
	if (item) {
		Countdown::Update(scene, dialog.Video(), next);
	}
	scenes.SetLabel(scene, dialog.Label());
	scenes.SetInPanel(scene, true);
}

void SceneButtonsPanel::Edit(const QString &uuid)
{
	const auto item = SceneButtons::Find(uuid);
	if (!item) {
		return;
	}
	ReadySceneDialog dialog(this, item->label, SceneButtons::Read(*item));
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}
	const ReadyScene content = dialog.Get();
	bool saved = scenes.Update(*item, content);
	if (dialog.LogoForAll()) {
		saved = scenes.SetLogoForAll(content) && saved;
	}
	if (dialog.Name() != item->label) {
		scenes.SetLabel(item->scene, dialog.Name());
	}
	if (!saved) {
		OBSMessageBox::warning(this, QTStr("JCStream.Ready.Edit"), QTStr("JCStream.Ready.SaveError"));
	}
}

void SceneButtonsPanel::Rename(const QString &uuid)
{
	const auto item = SceneButtons::Find(uuid);
	QString label = item ? item->label : QString();
	if (item && SceneButton::AskLabel(this, label)) {
		scenes.SetLabel(item->scene, label);
	}
}

void SceneButtonsPanel::Remove(const QString &uuid)
{
	if (const auto item = SceneButtons::Find(uuid)) {
		scenes.SetInPanel(item->scene, false);
	}
}

} // namespace JCStream
