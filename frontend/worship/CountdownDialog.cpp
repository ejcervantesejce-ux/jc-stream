#include "CountdownDialog.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

#include "moc_CountdownDialog.cpp"

namespace JCStream {

namespace {

constexpr const char *videoFiles = "*.mp4 *.mov *.m4v *.mkv *.avi *.webm *.wmv *.mpg *.mpeg *.ts";

} // namespace

CountdownDialog::CountdownDialog(QWidget *parent, const QString &label_, const QString &path_, const QString &selected,
				 std::vector<SceneButtons::Item> scenes_, std::vector<Camera> cameras_)
	: QDialog(parent),
	  scenes(std::move(scenes_)),
	  cameras(std::move(cameras_)),
	  path(path_)
{
	setWindowTitle(QTStr("JCStream.Countdown"));
	setMinimumWidth(460);

	auto help = new QLabel(QTStr("JCStream.Countdown.Help"), this);
	help->setWordWrap(true);

	video = new QLabel(this);
	/* A long name must not make the window wider. */
	video->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto choose = new QPushButton(QTStr("JCStream.Ready.Choose"), this);
	choose->setAutoDefault(false);
	connect(choose, &QPushButton::clicked, this, &CountdownDialog::ChooseVideo);
	auto videoRow = new QHBoxLayout;
	videoRow->addWidget(video, 1);
	videoRow->addWidget(choose);

	/* First the scenes and then the cameras. */
	next = new QComboBox(this);
	for (const SceneButtons::Item &scene : scenes) {
		next->addItem(QTStr("JCStream.Buttons.Scene").arg(scene.label), scene.Uuid());
	}
	for (const Camera &camera : cameras) {
		next->addItem(QTStr("JCStream.Buttons.Camera").arg(camera.name));
	}
	if (!selected.isEmpty()) {
		/* If it was deleted, nobody has chosen the new one yet. */
		next->setCurrentIndex(next->findData(selected));
	}

	label = new QLineEdit(label_, this);
	label->setMaxLength(60);
	label->setPlaceholderText(QTStr("JCStream.Countdown"));

	auto form = new QFormLayout;
	form->addRow(QTStr("JCStream.Countdown.Video"), videoRow);
	form->addRow(QTStr("JCStream.Countdown.Next"), next);
	form->addRow(QTStr("JCStream.Ready.Name"), label);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(next, &QComboBox::currentIndexChanged, this, &CountdownDialog::UpdateVideo);

	auto layout = new QVBoxLayout(this);
	layout->addWidget(help);
	layout->addLayout(form);
	layout->addWidget(buttons);

	UpdateVideo();
}

void CountdownDialog::ChooseVideo()
{
	const QString start = path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)
					     : QFileInfo(path).path();
	const QString chosen = QFileDialog::getOpenFileName(
		this, QTStr("JCStream.Countdown.Video"), start,
		QStringLiteral("%1 (%2)").arg(QTStr("JCStream.Countdown.Files"), videoFiles));
	if (!chosen.isEmpty()) {
		path = chosen;
		UpdateVideo();
	}
}

void CountdownDialog::UpdateVideo()
{
	const QFileInfo file(path);
	const bool missing = !path.isEmpty() && !file.exists();
	video->setText(path.isEmpty() ? QTStr("JCStream.Countdown.NoVideo")
		       : missing      ? QTStr("JCStream.Ready.Missing").arg(file.fileName())
				      : file.fileName());
	video->setToolTip(path);
	setClasses(video, missing ? "text-warning" : "");
	accept->setEnabled(!path.isEmpty() && !missing && next->currentIndex() >= 0);
}

QString CountdownDialog::Label() const
{
	const QString text = label->text().trimmed();
	return text.isEmpty() ? QTStr("JCStream.Countdown") : text;
}

OBSSource CountdownDialog::Next() const
{
	const size_t index = next->currentIndex();
	return index < scenes.size() ? scenes[index].scene : OBSSource();
}

const Camera &CountdownDialog::SelectedCamera() const
{
	return cameras[next->currentIndex() - scenes.size()];
}

} // namespace JCStream
