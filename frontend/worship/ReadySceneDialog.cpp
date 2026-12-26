#include "ReadySceneDialog.hpp"
#include "PictureDialog.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_ReadySceneDialog.cpp"

namespace JCStream {

namespace {

constexpr QSize horizontalPreview(560, 315);
constexpr QSize verticalPreview(144, 256);
constexpr int previewDelay = 120;

void ShowColor(QPushButton *button, const QColor &color)
{
	QPixmap sample(32, 16);
	sample.fill(color);
	button->setIcon(sample);
	button->setIconSize(sample.size());
	button->setText(color.name());
}

void ShowPreview(QLabel *label, const ReadyScene &scene, const QSize &size)
{
	const qreal ratio = label->devicePixelRatioF();
	/* Drawn larger, because the lines are very thin. */
	const QImage image = DrawReadyScene(scene, size * 2 * ratio);
	QPixmap pixmap =
		QPixmap::fromImage(image.scaled(size * ratio, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
	pixmap.setDevicePixelRatio(ratio);
	label->setPixmap(pixmap);
}

} // namespace

ReadySceneDialog::ReadySceneDialog(QWidget *parent, const QString &name_, const ReadyScene &scene_)
	: QDialog(parent),
	  scene(scene_)
{
	setWindowTitle(QTStr("JCStream.Ready.Edit"));

	previewTimer.setSingleShot(true);
	previewTimer.setInterval(previewDelay);
	connect(&previewTimer, &QTimer::timeout, this, &ReadySceneDialog::UpdatePreview);
	const auto changed = qOverload<>(&QTimer::start);

	name = new QLineEdit(name_, this);
	name->setMaxLength(60);
	title = new QLineEdit(scene.title, this);
	title->setMaxLength(120);
	connect(title, &QLineEdit::textChanged, &previewTimer, changed);
	detail = new QPlainTextEdit(scene.detail, this);
	detail->setTabChangesFocus(true);
	detail->setFixedHeight(detail->fontMetrics().lineSpacing() * 4 + 16);
	connect(detail, &QPlainTextEdit::textChanged, &previewTimer, changed);

	background = AddColor(scene.background, "JCStream.Ready.Background");
	ornament = AddColor(scene.ornament, "JCStream.Ready.Ornament");

	auto form = new QFormLayout;
	form->addRow(QTStr("JCStream.Ready.Name"), name);
	form->addRow(QTStr("JCStream.Ready.Text.Title"), title);
	form->addRow(QTStr("JCStream.Ready.Text.Detail"), detail);
	form->addRow(QTStr("JCStream.Ready.Background"), background);
	form->addRow(QTStr("JCStream.Ready.Ornament"), ornament);
	picture = AddPicture(form, "JCStream.Ready.Picture", "JCStream.Ready.None", scene.picture);
	logo = AddPicture(form, "JCStream.Ready.Logo", "JCStream.Ready.NoLogo", scene.logo);

	using Place = ReadyScene::LogoPlace;
	logoPlace = new QComboBox(this);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.Center"), (int)Place::Center);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.TopLeft"), (int)Place::TopLeft);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.TopRight"), (int)Place::TopRight);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.BottomLeft"), (int)Place::BottomLeft);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.BottomRight"), (int)Place::BottomRight);
	logoPlace->setCurrentIndex(std::max(0, logoPlace->findData((int)scene.logoPlace)));
	connect(logoPlace, &QComboBox::currentIndexChanged, &previewTimer, changed);
	form->addRow(QTStr("JCStream.Ready.LogoPlace"), logoPlace);

	logoSize = new QSlider(Qt::Horizontal, this);
	logoSize->setRange(50, 200);
	logoSize->setValue(scene.logoSize);
	connect(logoSize, &QSlider::valueChanged, &previewTimer, changed);
	form->addRow(QTStr("JCStream.Ready.LogoSize"), logoSize);

	logoForAll = new QCheckBox(QTStr("JCStream.Ready.LogoForAll"), this);

	horizontal = new QLabel(this);
	horizontal->setFixedSize(horizontalPreview);
	vertical = new QLabel(this);
	vertical->setFixedSize(verticalPreview);

	auto previews = new QVBoxLayout;
	previews->addWidget(horizontal, 0, Qt::AlignHCenter);
	previews->addWidget(vertical, 0, Qt::AlignHCenter);
	previews->addStretch();

	auto fields = new QVBoxLayout;
	fields->addLayout(form);
	fields->addWidget(logoForAll);
	fields->addStretch();

	auto columns = new QHBoxLayout;
	columns->addLayout(fields, 1);
	columns->addLayout(previews);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	auto accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	accept->setEnabled(!Name().isEmpty());
	connect(name, &QLineEdit::textChanged, accept, [this, accept]() { accept->setEnabled(!Name().isEmpty()); });
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addLayout(columns, 1);
	layout->addWidget(buttons);

	/* The text is what changes the most. */
	title->setFocus();
	title->selectAll();

	UpdatePictures();
	UpdatePreview();
}

QPushButton *ReadySceneDialog::AddColor(QColor &color, const char *text)
{
	auto button = new QPushButton(this);
	button->setAutoDefault(false);
	ShowColor(button, color);
	connect(button, &QPushButton::clicked, this, [this, button, &color, text]() {
		const QColor chosen = QColorDialog::getColor(color, this, QTStr(text));
		if (chosen.isValid()) {
			color = chosen;
			ShowColor(button, color);
			UpdatePreview();
		}
	});
	return button;
}

ReadySceneDialog::PictureRow ReadySceneDialog::AddPicture(QFormLayout *form, const char *text, const char *empty,
							  QString &path)
{
	PictureRow row;
	row.name = new QLabel(QTStr(empty), this);
	/* A long name must not make the window wider. */
	row.name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	row.name->setProperty("empty", QTStr(empty));

	auto choose = new QPushButton(QTStr("JCStream.Ready.Choose"), this);
	choose->setAutoDefault(false);
	connect(choose, &QPushButton::clicked, this, [this, &path]() {
		PictureDialog dialog(this, path);
		if (dialog.exec() == QDialog::Accepted && !dialog.Selected().isEmpty()) {
			path = dialog.Selected();
			UpdatePictures();
			UpdatePreview();
		}
	});

	row.clear = new QToolButton(this);
	row.clear->setProperty("class", "icon-trash");
	row.clear->setToolTip(QTStr("JCStream.Destination.Remove"));
	connect(row.clear, &QToolButton::clicked, this, [this, &path]() {
		path.clear();
		UpdatePictures();
		UpdatePreview();
	});

	auto layout = new QHBoxLayout;
	layout->addWidget(row.name, 1);
	layout->addWidget(choose);
	layout->addWidget(row.clear);
	form->addRow(QTStr(text), layout);
	return row;
}

void ReadySceneDialog::UpdatePictures()
{
	auto show = [](const PictureRow &row, const QString &path) {
		const QFileInfo file(path);
		const bool missing = !path.isEmpty() && !file.exists();
		row.name->setText(path.isEmpty() ? row.name->property("empty").toString()
				  : missing      ? QTStr("JCStream.Ready.Missing").arg(file.fileName())
						 : file.fileName());
		row.name->setToolTip(path);
		setClasses(row.name, missing ? "text-warning" : "");
		row.clear->setEnabled(!path.isEmpty());
	};
	show(picture, scene.picture);
	show(logo, scene.logo);
	logoPlace->setEnabled(!scene.logo.isEmpty());
	logoSize->setEnabled(!scene.logo.isEmpty());
}

void ReadySceneDialog::UpdatePreview()
{
	const ReadyScene current = Get();
	ShowPreview(horizontal, current, horizontalPreview);
	ShowPreview(vertical, current, verticalPreview);
}

QString ReadySceneDialog::Name() const
{
	return name->text().trimmed();
}

ReadyScene ReadySceneDialog::Get() const
{
	ReadyScene result = scene;
	result.title = title->text().trimmed();
	result.detail = detail->toPlainText().trimmed();
	result.logoPlace = (ReadyScene::LogoPlace)logoPlace->currentData().toInt();
	result.logoSize = logoSize->value();
	return result;
}

bool ReadySceneDialog::LogoForAll() const
{
	return logoForAll->isChecked();
}

} // namespace JCStream
