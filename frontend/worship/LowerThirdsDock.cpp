#include "LowerThirdsDock.hpp"
#include "LowerThirdDialog.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QStyleOptionButton>
#include <QToolButton>
#include <QVBoxLayout>

#include "moc_LowerThirdsDock.cpp"

namespace JCStream {

namespace {

/* Ends the lines that do not fit with "…" instead of cutting them on both sides. */
class LowerThirdButton : public QPushButton {
public:
	LowerThirdButton(const QStringList &lines_, QWidget *parent) : QPushButton(parent), lines(lines_)
	{
		setAccessibleName(lines.join(", "));
		SetLines(lines);
		/* The theme's buttons are only as tall as one line. */
		setStyleSheet("QPushButton { height: 40px; max-height: 40px; }");
		/* A long name does not make the panel wider. */
		setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
	}

protected:
	void resizeEvent(QResizeEvent *event) override
	{
		QPushButton::resizeEvent(event);
		ensurePolished();
		QStyleOptionButton option;
		initStyleOption(&option);
		const int available = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this).width();
		QStringList fitted;
		for (const QString &line : lines) {
			fitted += fontMetrics().elidedText(line, Qt::ElideRight, available);
		}
		SetLines(fitted);
	}

private:
	void SetLines(const QStringList &shown)
	{
		/* A name can have an "&", which would become a shortcut. */
		setText(shown.join("\n").replace("&", "&&"));
	}

	QStringList lines;
};

} // namespace

LowerThirdsDock::LowerThirdsDock(QWidget *parent) : QWidget(parent)
{
	const bool supported = LowerThirds::Supported();

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);

	help = new QLabel(QTStr(supported ? "JCStream.LowerThirds.Empty" : "JCStream.LowerThirds.Unsupported"), this);
	help->setWordWrap(true);
	help->setAlignment(Qt::AlignCenter);
	layout->addWidget(help);

	auto content = new QWidget(this);
	rows = new QVBoxLayout(content);
	rows->setContentsMargins(0, 0, 0, 0);
	rows->setAlignment(Qt::AlignTop);

	auto scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);
	layout->addWidget(scroll, 1);

	auto add = new QPushButton(QTStr("JCStream.LowerThirds.Add"), this);
	add->setEnabled(supported);
	connect(add, &QPushButton::clicked, this, [this]() { Edit(QString()); });
	layout->addWidget(add);

	connect(&lowerThirds, &LowerThirds::ListChanged, this, &LowerThirdsDock::UpdateList);
	connect(&lowerThirds, &LowerThirds::ShownChanged, this, &LowerThirdsDock::UpdateShown);
	UpdateList();
}

void LowerThirdsDock::UpdateList()
{
	buttons.clear();
	while (QLayoutItem *item = rows->takeAt(0)) {
		/* The click that changed the list may still be running in one of them. */
		item->widget()->hide();
		item->widget()->deleteLater();
		delete item;
	}

	for (const LowerThird &lowerThird : lowerThirds.List()) {
		const QString id = lowerThird.id;

		auto row = new QWidget(this);
		auto line = new QHBoxLayout(row);
		line->setContentsMargins(0, 0, 0, 0);

		QStringList lines{lowerThird.name};
		if (!lowerThird.detail.isEmpty()) {
			lines += lowerThird.detail;
		}
		auto button = new LowerThirdButton(lines, row);
		button->setToolTip(QTStr("JCStream.LowerThirds.Button.Help"));
		button->setCheckable(true);
		button->setEnabled(LowerThirds::Supported());
		connect(button, &QPushButton::clicked, this, [this, id]() { Toggle(id); });
		line->addWidget(button, 1);
		buttons[id] = button;

		auto more = new QToolButton(row);
		more->setText("⋯");
		more->setStyleSheet("QToolButton::menu-indicator { image: none; }");
		more->setAccessibleName(QTStr("JCStream.LowerThirds.Edit"));
		more->setPopupMode(QToolButton::InstantPopup);
		auto menu = new QMenu(more);
		connect(menu->addAction(QTStr("JCStream.Destination.Edit")), &QAction::triggered, this,
			[this, id]() { Edit(id); });
		connect(menu->addAction(QTStr("JCStream.Destination.Remove")), &QAction::triggered, this,
			[this, id]() { Remove(id); });
		more->setMenu(menu);
		line->addWidget(more);

		rows->addWidget(row);
	}

	help->setVisible(lowerThirds.List().empty() || !LowerThirds::Supported());
	UpdateShown();
}

void LowerThirdsDock::UpdateShown()
{
	const QString shown = lowerThirds.Shown();
	for (auto &[id, button] : buttons) {
		button->setChecked(id == shown);
	}
}

void LowerThirdsDock::Toggle(const QString &id)
{
	if (lowerThirds.Shown() == id) {
		lowerThirds.Hide();
	} else {
		lowerThirds.Show(id);
	}
	/* The click changes the button, even if nothing could be shown. */
	UpdateShown();
}

void LowerThirdsDock::Edit(const QString &id)
{
	LowerThird edited;
	if (const LowerThird *existing = lowerThirds.Find(id)) {
		edited = *existing;
	} else if (!lowerThirds.List().empty()) {
		/* A new one looks like the last one. */
		edited = lowerThirds.List().back();
		edited.id.clear();
		edited.name.clear();
		edited.detail.clear();
	}

	LowerThirdDialog dialog(this, edited);
	if (dialog.exec() == QDialog::Accepted) {
		lowerThirds.Update(dialog.Get());
	}
}

void LowerThirdsDock::Remove(const QString &id)
{
	const LowerThird *lowerThird = lowerThirds.Find(id);
	if (lowerThird && QMessageBox::question(this, QTStr("JCStream.LowerThirds"),
						QTStr("JCStream.Destination.RemoveQuestion").arg(lowerThird->name)) ==
				  QMessageBox::Yes) {
		lowerThirds.Remove(id);
	}
}

} // namespace JCStream
