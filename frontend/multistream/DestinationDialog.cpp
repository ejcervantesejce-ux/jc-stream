#include "DestinationDialog.hpp"

#include <OBSApp.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "moc_DestinationDialog.cpp"

namespace JCStream {

DestinationDialog::DestinationDialog(QWidget *parent, const Destination &destination_, bool askForKey)
	: QDialog(parent),
	  destination(destination_)
{
	const bool isNew = destination.platform.isEmpty();
	setWindowTitle(QTStr(isNew ? "JCStream.Destination.Add" : "JCStream.Destination.Edit"));
	setMinimumWidth(480);

	platform = new QComboBox(this);
	for (const Platform &item : Platforms()) {
		const bool custom = item.server[0] == '\0' && item.keyPage[0] == '\0';
		platform->addItem(custom ? QTStr("JCStream.Platform.Custom") : QString(item.name), QString(item.id));
	}

	name = new QLineEdit(this);

	format = new QComboBox(this);
	format->addItem(QTStr("JCStream.Format.Horizontal"), false);
	format->addItem(QTStr("JCStream.Format.Vertical"), true);

	help = new QLabel(this);
	help->setWordWrap(true);
	help->setTextFormat(Qt::RichText);
	help->setOpenExternalLinks(true);

	server = new QLineEdit(this);
	server->setPlaceholderText("rtmps://");

	key = new QLineEdit(this);
	key->setEchoMode(QLineEdit::Password);
	showKey = new QPushButton(QTStr("Show"), this);
	showKey->setCheckable(true);
	connect(showKey, &QPushButton::toggled, this, [this](bool show) {
		key->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
		showKey->setText(QTStr(show ? "Hide" : "Show"));
	});

	auto keyRow = new QHBoxLayout;
	keyRow->addWidget(key);
	keyRow->addWidget(showKey);

	form = new QFormLayout;
	form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
	form->addRow(QTStr("JCStream.Destination.Platform"), platform);
	form->addRow(QTStr("JCStream.Destination.Name"), name);
	form->addRow(QTStr("JCStream.Destination.Format"), format);
	form->addRow(QTStr("JCStream.Destination.Server"), server);
	form->addRow(QTStr("JCStream.Destination.Key"), keyRow);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	accept = buttons->button(QDialogButtonBox::Ok);
	accept->setText(QTStr(askForKey ? "JCStream.Destination.SaveAndStart" : "JCStream.Destination.Save"));
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	if (askForKey) {
		auto reason = new QLabel(QTStr(destination.IsComplete() ? "JCStream.Destination.NewKeyNeeded"
									: "JCStream.Destination.KeyNeeded")
						 .arg(destination.name),
					 this);
		reason->setWordWrap(true);
		layout->addWidget(reason);
	}
	layout->addLayout(form);
	layout->addWidget(help);
	layout->addWidget(buttons);

	if (!isNew) {
		platform->setCurrentIndex(platform->findData(GetPlatform(destination.platform).id));
		name->setText(destination.name);
		format->setCurrentIndex(destination.vertical ? 1 : 0);
		server->setText(destination.server);
		key->setText(destination.key);
	}
	PlatformChanged(isNew);

	connect(platform, &QComboBox::currentIndexChanged, this, [this]() { PlatformChanged(true); });
	connect(server, &QLineEdit::textChanged, this, &DestinationDialog::UpdateAcceptButton);
	connect(name, &QLineEdit::textChanged, this, &DestinationDialog::UpdateAcceptButton);
	connect(key, &QLineEdit::textChanged, this, &DestinationDialog::UpdateAcceptButton);

	if (askForKey) {
		QLineEdit *field = server->text().isEmpty() ? server : key;
		field->setFocus();
		field->selectAll();
	}
}

void DestinationDialog::PlatformChanged(bool resetFields)
{
	const Platform selected = GetPlatform(platform->currentData().toString());

	QString text = QTStr(selected.help);
	if (selected.keyPage[0] != '\0') {
		text += QStringLiteral(" <a href=\"%1\">%2</a>")
				.arg(selected.keyPage, QTStr("JCStream.Destination.OpenPage").arg(selected.name));
	}
	help->setText(text);

	if (resetFields) {
		if (name->text().isEmpty() || name->text() == automaticName) {
			automaticName = platform->currentText();
			name->setText(automaticName);
		}
		format->setCurrentIndex(selected.vertical ? 1 : 0);
		server->setText(selected.server);
		key->clear();
	}
	UpdateAcceptButton();
}

void DestinationDialog::UpdateAcceptButton()
{
	const QString url = server->text().trimmed();
	const bool validServer = url.isEmpty() || url.startsWith("rtmp://", Qt::CaseInsensitive) ||
				 url.startsWith("rtmps://", Qt::CaseInsensitive);
	const bool hasKey = !url.isEmpty() && !key->text().trimmed().isEmpty();
	accept->setEnabled(validServer && !name->text().trimmed().isEmpty() && (hasKey || !keyRequired));
}

void DestinationDialog::ShowOnlyPlatformFields()
{
	const Platform known = GetPlatform(destination.platform);

	setWindowTitle(destination.name);
	form->setRowVisible(platform, false);
	form->setRowVisible(name, false);
	/* Shown anyway if it was changed by hand. */
	const bool fixedServer = known.server[0] != '\0' && destination.server == known.server;
	form->setRowVisible(server, !fixedServer);

	/* A destination that exists can be saved without a key, to erase it. */
	keyRequired = destination.id.isEmpty();
	UpdateAcceptButton();

	(server->text().isEmpty() ? server : key)->setFocus();
	key->selectAll();
}

Destination DestinationDialog::GetDestination() const
{
	Destination result = destination;
	result.platform = platform->currentData().toString();
	result.name = name->text().trimmed();
	result.vertical = format->currentData().toBool();
	result.server = server->text().trimmed();
	result.key = key->text().trimmed();
	if (result.key != destination.key || result.server != destination.server) {
		result.keyUsed = false;
	}
	return result;
}

} // namespace JCStream
