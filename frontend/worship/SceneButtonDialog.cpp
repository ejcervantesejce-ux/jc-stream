#include "SceneButtonDialog.hpp"

#include <OBSApp.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "moc_SceneButtonDialog.cpp"

namespace JCStream {

SceneButtonDialog::SceneButtonDialog(QWidget *parent, std::vector<SceneButtons::Item> scenes_,
				     std::vector<Camera> cameras_)
	: QDialog(parent),
	  scenes(std::move(scenes_)),
	  cameras(std::move(cameras_))
{
	setWindowTitle(QTStr("JCStream.Buttons.Add"));
	setMinimumWidth(420);

	auto help = new QLabel(QTStr("JCStream.Buttons.Add.Help"), this);
	help->setWordWrap(true);

	/* First the scenes and then the cameras. */
	target = new QComboBox(this);
	for (const SceneButtons::Item &scene : scenes) {
		target->addItem(QTStr("JCStream.Buttons.Scene").arg(scene.label), scene.label);
	}
	for (const Camera &camera : cameras) {
		target->addItem(QTStr("JCStream.Buttons.Camera").arg(camera.name), camera.name);
	}
	label = new QLineEdit(this);
	label->setMaxLength(60);
	/* Empty, it takes the name of what was chosen. */
	auto suggest = [this]() {
		label->setPlaceholderText(target->currentData().toString());
	};
	connect(target, &QComboBox::currentIndexChanged, this, suggest);
	suggest();

	auto form = new QFormLayout;
	form->addRow(QTStr("JCStream.Buttons.Target"), target);
	form->addRow(QTStr("JCStream.Ready.Name"), label);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	auto accept = buttons->addButton(QTStr("JCStream.Buttons.Add"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	accept->setEnabled(target->count() > 0);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addWidget(help);
	layout->addLayout(form);
	layout->addWidget(buttons);
}

OBSSource SceneButtonDialog::Scene() const
{
	const size_t index = target->currentIndex();
	return index < scenes.size() ? scenes[index].scene : OBSSource();
}

const Camera &SceneButtonDialog::SelectedCamera() const
{
	return cameras[target->currentIndex() - scenes.size()];
}

QString SceneButtonDialog::Label() const
{
	const QString text = label->text().trimmed();
	return text.isEmpty() ? target->currentData().toString() : text;
}

} // namespace JCStream
