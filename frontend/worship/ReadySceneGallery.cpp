#include "ReadySceneGallery.hpp"
#include "SceneButtons.hpp"

#include <OBSApp.hpp>

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include "moc_ReadySceneGallery.cpp"

namespace JCStream {

namespace {

constexpr QSize thumbnailSize(208, 117);
constexpr QSize cellSize(224, 160);
constexpr int columns = 4;
constexpr int rows = 2;

} // namespace

ReadySceneGallery::ReadySceneGallery(QWidget *parent) : QDialog(parent)
{
	setWindowTitle(QTStr("JCStream.Ready.Add"));

	auto help = new QLabel(QTStr("JCStream.Ready.Add.Help"), this);
	help->setWordWrap(true);

	tabs = new QTabWidget(this);
	lists.push_back(AddTab("JCStream.Ready.AllYear", false));
	lists.push_back(AddTab("JCStream.Ready.Seasonal", true));

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	auto all = buttons->addButton(QTStr("JCStream.Ready.SelectAll"), QDialogButtonBox::ActionRole);
	all->setAutoDefault(false);
	connect(all, &QPushButton::clicked, this, [this]() { lists[tabs->currentIndex()]->selectAll(); });
	accept = buttons->addButton(QString(), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addWidget(help);
	layout->addWidget(tabs, 1);
	layout->addWidget(buttons);

	UpdateCount();
}

QListWidget *ReadySceneGallery::AddTab(const char *title, bool seasonal)
{
	auto list = new QListWidget(this);
	list->setViewMode(QListView::IconMode);
	list->setMovement(QListView::Static);
	list->setResizeMode(QListView::Adjust);
	list->setSelectionMode(QAbstractItemView::MultiSelection);
	list->setIconSize(thumbnailSize);
	list->setGridSize(cellSize);
	/* With room for the scroll bar, so that it does not take a column. */
	list->setMinimumSize(cellSize.width() * columns + 30, cellSize.height() * rows + 10);

	const qreal ratio = devicePixelRatioF();
	const std::vector<ReadySceneDesign> &designs = ReadySceneDesigns();
	for (size_t i = 0; i < designs.size(); i++) {
		if (designs[i].seasonal != seasonal) {
			continue;
		}
		/* Drawn larger, because the lines are very thin. */
		const QImage image = DrawReadyScene(SceneButtons::FromDesign(designs[i]), thumbnailSize * 4);
		QPixmap pixmap = QPixmap::fromImage(
			image.scaled(thumbnailSize * ratio, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
		pixmap.setDevicePixelRatio(ratio);
		QIcon icon(pixmap);
		/* Without the tint of the selection. */
		icon.addPixmap(pixmap, QIcon::Selected);

		auto item = new QListWidgetItem(icon, QTStr(designs[i].name), list);
		item->setData(Qt::UserRole, (int)i);
	}
	connect(list, &QListWidget::itemSelectionChanged, this, &ReadySceneGallery::UpdateCount);

	tabs->addTab(list, QTStr(title));
	return list;
}

void ReadySceneGallery::UpdateCount()
{
	const size_t count = Selected().size();
	accept->setText(QTStr("JCStream.Ready.Add.Accept").arg(count));
	accept->setEnabled(count > 0);
}

std::vector<const ReadySceneDesign *> ReadySceneGallery::Selected() const
{
	std::vector<const ReadySceneDesign *> selected;
	for (QListWidget *list : lists) {
		for (int i = 0; i < list->count(); i++) {
			const QListWidgetItem *item = list->item(i);
			if (item->isSelected()) {
				selected.push_back(&ReadySceneDesigns()[item->data(Qt::UserRole).toInt()]);
			}
		}
	}
	return selected;
}

} // namespace JCStream
