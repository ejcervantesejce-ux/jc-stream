#include "OverlaysDock.hpp"
#include "OverlayDialog.hpp"
#include "SceneButton.hpp"

#include <studio/CardLayout.hpp>
#include <studio/Look.hpp>

#include <OBSApp.hpp>

#include <vertical-scroll-area.hpp>

#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QVBoxLayout>

#include "moc_OverlaysDock.cpp"

namespace JCStream {

OverlaysDock::OverlaysDock(QWidget *parent, bool cards_) : QWidget(parent), cards(cards_)
{
	auto content = new QWidget(this);
	if (cards) {
		rows = new CardLayout(content, 170, 4);
	} else {
		rows = new QVBoxLayout(content);
		rows->setContentsMargins(0, 0, 0, 0);
		rows->setAlignment(Qt::AlignTop);
	}

	scroll = new VScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);

	auto add = new QPushButton(QTStr("JCStream.Overlays.Add"), this);
	connect(add, &QPushButton::clicked, this, &OverlaysDock::Add);
	auto style = new QPushButton(QTStr("JCStream.Overlays.Style"), this);
	connect(style, &QPushButton::clicked, this, &OverlaysDock::ChangeStyle);

	auto layout = new QVBoxLayout(this);
	if (cards) {
		layout->setContentsMargins(0, 0, 0, 0);
		Look::SetKind(add, "small");
		add->setIcon(Look::TextIcon("plus"));
		add->setIconSize(Look::iconWithText);
		add->setText(QTStr("JCStream.Studio.Add"));
		Look::SetKind(style, "small");
		style->setIcon(Look::TextIcon("palette"));
		style->setIconSize(Look::iconWithText);
		auto header = new QHBoxLayout;
		header->setSpacing(10);
		header->addWidget(Look::Label(this, "title", QTStr("JCStream.Overlays")));
		header->addWidget(Look::Label(this, "muted", QTStr("JCStream.Studio.Overlays.Help")));
		header->addStretch();
		header->addWidget(style);
		header->addWidget(add);
		layout->addLayout(header);
		layout->addWidget(scroll, 1);
	} else {
		layout->setContentsMargins(4, 4, 4, 4);
		layout->addWidget(scroll, 1);
		layout->addWidget(add);
		layout->addWidget(style);
	}

	connect(&overlays, &Overlays::ListChanged, this, &OverlaysDock::UpdateList);
	connect(&overlays, &Overlays::ShownChanged, this, &OverlaysDock::UpdateShown);
	UpdateList();
}

void OverlaysDock::UpdateList()
{
	for (auto &[id, button] : buttons) {
		rows->removeWidget(button);
		button->hide();
		/* The change may come from the menu of the button. */
		button->deleteLater();
	}
	buttons.clear();

	for (const Overlay &overlay : overlays.List()) {
		const QString id = overlay.id;
		auto button = cards ? new SceneButton(rows->parentWidget(), SceneButton::Style::OverlayCard)
				    : new SceneButton(this);
		button->SetDetail(overlay.title.isEmpty() ? QTStr("JCStream.Studio.Overlays.NoName") : overlay.title);
		button->SetText(overlay.label);
		button->SetHelp(QTStr(overlay.title.isEmpty() ? "JCStream.Overlays.Button.Empty"
							      : "JCStream.Overlays.Button.Help"));
		connect(button, &SceneButton::Clicked, this, [this, id]() { Toggle(id); });
		button->Menu()->addAction(QTStr("JCStream.Overlays.Edit.Action"), this, [this, id]() { Edit(id); });
		button->Menu()->addAction(QTStr("JCStream.Destination.Remove"), this, [this, id]() { Remove(id); });
		rows->addWidget(button);
		buttons[id] = button;
	}
	UpdateShown();
	if (cards) {
		return;
	}

	/* Otherwise the scroll bar would cover the buttons when there are many. */
	rows->activate();
	scroll->setMinimumWidth(rows->totalMinimumSize().width() + scroll->verticalScrollBar()->sizeHint().width());
}

void OverlaysDock::UpdateShown()
{
	for (auto &[id, button] : buttons) {
		button->SetOnAir(overlays.IsShown(id));
	}
}

void OverlaysDock::Toggle(const QString &id)
{
	const Overlay *overlay = overlays.Find(id);
	if (overlay && overlay->title.isEmpty() && overlay->shape != Overlay::Shape::Frame && !overlays.IsShown(id)) {
		/* Nobody has written the name yet, and an empty one must not go on air. */
		UpdateShown();
		Edit(id);
	} else {
		overlays.Toggle(id);
	}
	/* The click changes the button, even if nothing was shown. */
	UpdateShown();
}

void OverlaysDock::Add()
{
	OverlayDialog dialog(this, Overlay(), overlays.Style());
	if (dialog.exec() == QDialog::Accepted) {
		overlays.Update(dialog.Get());
	}
}

void OverlaysDock::Edit(const QString &id)
{
	const Overlay *overlay = overlays.Find(id);
	if (!overlay) {
		return;
	}
	OverlayDialog dialog(this, *overlay, overlays.Style());
	if (dialog.exec() == QDialog::Accepted) {
		overlays.Update(dialog.Get());
	}
}

void OverlaysDock::Remove(const QString &id)
{
	const Overlay *overlay = overlays.Find(id);
	if (overlay && QMessageBox::question(this, QTStr("JCStream.Overlays"),
					     QTStr("JCStream.Destination.RemoveQuestion").arg(overlay->label)) ==
			       QMessageBox::Yes) {
		overlays.Remove(id);
	}
}

void OverlaysDock::ChangeStyle()
{
	OverlayStyleDialog dialog(this, overlays.Style());
	if (dialog.exec() == QDialog::Accepted) {
		overlays.SetStyle(dialog.Get());
	}
}

} // namespace JCStream
