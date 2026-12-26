#include "PictureDialog.hpp"
#include "ReadyScene.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

#include "moc_PictureDialog.cpp"

namespace JCStream {

namespace {

constexpr const char *configSection = "JCStream";
constexpr const char *configName = "PictureFolder";
constexpr QSize thumbnailSize(150, 100);
constexpr int refreshDelay = 400;

QStringList NameFilters()
{
	QStringList filters;
	for (const QByteArray &format : QImageReader::supportedImageFormats()) {
		filters.append("*." + QString::fromLatin1(format));
	}
	return filters;
}

QString SavedFolder()
{
	const QString saved = QT_UTF8(config_get_string(App()->GetUserConfig(), configSection, configName));
	if (!saved.isEmpty() && QDir(saved).exists()) {
		return saved;
	}
	const QString folder =
		QDir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).filePath("JC Stream");
	QDir().mkpath(folder);
	return folder;
}

/** A medium gray, where both the white and the black logos can be seen. */
QPixmap Thumbnail(const QImage &image)
{
	const qreal ratio = 2;
	QPixmap pixmap(thumbnailSize * ratio);
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(QColor("#7b7f86"));
	if (!image.isNull()) {
		const QSizeF size = QSizeF(image.size()).scaled(thumbnailSize, Qt::KeepAspectRatio);
		QPainter painter(&pixmap);
		painter.setRenderHint(QPainter::SmoothPixmapTransform);
		painter.drawImage(QRectF(QPointF((thumbnailSize.width() - size.width()) / 2,
						 (thumbnailSize.height() - size.height()) / 2),
					 size),
				  image);
	}
	return pixmap;
}

void SetThumbnail(QListWidgetItem *item, const QImage &image)
{
	const QPixmap pixmap = Thumbnail(image);
	QIcon icon(pixmap);
	/* Without the tint of the selection. */
	icon.addPixmap(pixmap, QIcon::Selected);
	item->setIcon(icon);
}

} // namespace

PictureDialog::PictureDialog(QWidget *parent, const QString &current) : QDialog(parent)
{
	setWindowTitle(QTStr("JCStream.Pictures"));
	resize(720, 520);

	auto help = new QLabel(QTStr("JCStream.Pictures.Help"), this);
	help->setWordWrap(true);

	folderName = new QLabel(this);
	folderName->setTextInteractionFlags(Qt::TextSelectableByMouse);
	folderName->setWordWrap(true);

	auto upload = new QPushButton(QTStr("JCStream.Pictures.Upload"), this);
	connect(upload, &QPushButton::clicked, this, &PictureDialog::Upload);
	auto open = new QPushButton(QTStr("JCStream.Pictures.Open"), this);
	connect(open, &QPushButton::clicked, this,
		[this]() { QDesktopServices::openUrl(QUrl::fromLocalFile(folder)); });
	auto change = new QPushButton(QTStr("JCStream.Pictures.Change"), this);
	connect(change, &QPushButton::clicked, this, &PictureDialog::ChangeFolder);
	for (QPushButton *button : {upload, open, change}) {
		button->setAutoDefault(false);
	}

	list = new QListWidget(this);
	list->setViewMode(QListView::IconMode);
	list->setMovement(QListView::Static);
	list->setResizeMode(QListView::Adjust);
	list->setIconSize(thumbnailSize);
	list->setGridSize(thumbnailSize + QSize(20, 40));
	list->setTextElideMode(Qt::ElideMiddle);

	auto actions = new QHBoxLayout;
	actions->addWidget(upload);
	actions->addWidget(open);
	actions->addWidget(change);
	actions->addStretch();

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	use = buttons->addButton(QTStr("JCStream.Pictures.Use"), QDialogButtonBox::AcceptRole);
	use->setDefault(true);
	use->setEnabled(false);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(list, &QListWidget::itemSelectionChanged, this,
		[this]() { use->setEnabled(!list->selectedItems().isEmpty()); });
	connect(list, &QListWidget::itemDoubleClicked, this, &QDialog::accept);

	auto layout = new QVBoxLayout(this);
	layout->addWidget(help);
	layout->addLayout(actions);
	layout->addWidget(folderName);
	layout->addWidget(list, 1);
	layout->addWidget(buttons);

	connect(&loader, &QTimer::timeout, this, &PictureDialog::LoadThumbnail);

	/* While a file is copied to the folder, it changes many times. */
	auto refresh = new QTimer(this);
	refresh->setSingleShot(true);
	refresh->setInterval(refreshDelay);
	connect(refresh, &QTimer::timeout, this, [this]() { Refresh(Selected()); });
	connect(&watcher, &QFileSystemWatcher::directoryChanged, refresh, qOverload<>(&QTimer::start));

	SetFolder(SavedFolder());
	Refresh(current);
}

void PictureDialog::SetFolder(const QString &path)
{
	if (!watcher.directories().isEmpty()) {
		watcher.removePaths(watcher.directories());
	}
	folder = path;
	watcher.addPath(folder);
	folderName->setText(QDir::toNativeSeparators(folder));
}

void PictureDialog::Refresh(const QString &selected)
{
	list->clear();
	const QFileInfoList files =
		QDir(folder).entryInfoList(NameFilters(), QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
	for (const QFileInfo &file : files) {
		auto item = new QListWidgetItem(file.fileName(), list);
		item->setData(Qt::UserRole, file.absoluteFilePath());
		item->setToolTip(file.fileName());
		SetThumbnail(item, QImage());
		if (file.absoluteFilePath() == selected) {
			list->setCurrentItem(item);
		}
	}
	use->setEnabled(!list->selectedItems().isEmpty());
	nextThumbnail = 0;
	loader.start(0);
}

void PictureDialog::LoadThumbnail()
{
	QListWidgetItem *item = list->item(nextThumbnail++);
	if (!item) {
		loader.stop();
		return;
	}
	SetThumbnail(item, ReadPicture(item->data(Qt::UserRole).toString(), thumbnailSize * 2));
}

void PictureDialog::Upload()
{
	const QStringList files = QFileDialog::getOpenFileNames(
		this, QTStr("JCStream.Pictures.Upload"),
		QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
		QStringLiteral("%1 (%2)").arg(QTStr("JCStream.Pictures.Filter"), NameFilters().join(' ')));

	QString last;
	QStringList failed;
	for (const QString &file : files) {
		const QFileInfo info(file);
		if (info.absoluteDir() == QDir(folder)) {
			last = info.absoluteFilePath();
			continue;
		}
		QString target = QDir(folder).absoluteFilePath(info.fileName());
		for (int i = 2; QFile::exists(target); i++) {
			target = QDir(folder).absoluteFilePath(
				QStringLiteral("%1 %2.%3").arg(info.completeBaseName()).arg(i).arg(info.suffix()));
		}
		if (QFile::copy(file, target)) {
			last = target;
		} else {
			failed.append(info.fileName());
		}
	}
	if (!last.isEmpty()) {
		Refresh(last);
	}
	if (!failed.isEmpty()) {
		OBSMessageBox::warning(this, QTStr("JCStream.Pictures"),
				       QTStr("JCStream.Pictures.CopyError").arg(failed.join('\n')));
	}
}

void PictureDialog::ChangeFolder()
{
	const QString chosen = QFileDialog::getExistingDirectory(this, QTStr("JCStream.Pictures.Change"), folder);
	if (chosen.isEmpty()) {
		return;
	}
	config_t *config = App()->GetUserConfig();
	config_set_string(config, configSection, configName, QT_TO_UTF8(chosen));
	config_save_safe(config, "tmp", nullptr);
	SetFolder(chosen);
	Refresh(QString());
}

QString PictureDialog::Selected() const
{
	const QList<QListWidgetItem *> selected = list->selectedItems();
	return selected.isEmpty() ? QString() : selected.first()->data(Qt::UserRole).toString();
}

} // namespace JCStream
