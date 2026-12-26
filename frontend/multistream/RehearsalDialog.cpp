#include "RehearsalDialog.hpp"
#include "MultistreamEngine.hpp"
#include "Rehearsal.hpp"

#include <OBSApp.hpp>
#include <utility/display-helpers.hpp>
#include <widgets/OBSQTDisplay.hpp>

#include <qt-wrappers.hpp>

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTabBar>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_RehearsalDialog.cpp"

namespace JCStream {

namespace {

struct VerdictStyle {
	const char *mark;
	const char *color;
};

/* The same colors as the list of platforms. */
VerdictStyle Style(Verdict verdict)
{
	switch (verdict) {
	case Verdict::Good:
		return {"✓", "#1f9d55"};
	case Verdict::Warning:
		return {"!", "#d08700"};
	case Verdict::Bad:
		return {"✕", "#e5484d"};
	case Verdict::Unknown:
		break;
	}
	return {"?", "#8a8a8a"};
}

bool Has(const Report &report, Verdict verdict)
{
	return std::any_of(report.findings.begin(), report.findings.end(),
			   [&](const Finding &finding) { return finding.verdict == verdict; });
}

OBSSourceAutoRelease OpenVideo(const QString &path)
{
	if (path.isEmpty() || !QFileInfo::exists(path)) {
		return nullptr;
	}

	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "local_file", QT_TO_UTF8(path));
	obs_data_set_bool(settings, "looping", true);
	obs_data_set_bool(settings, "clear_on_media_end", false);
	OBSSourceAutoRelease source = obs_source_create_private("ffmpeg_source", "JC Stream Rehearsal", settings);
	/* It is in no scene, so it is only heard on the speakers of this computer. */
	obs_source_set_monitoring_enabled(source, true);
	return source;
}

} // namespace

RehearsalDialog::RehearsalDialog(QWidget *parent, MultistreamEngine *engine_) : QDialog(parent), engine(engine_)
{
	const Rehearsal &rehearsal = engine->GetRehearsal();
	const Measurements &measurements = rehearsal.Result();
	report = Review(measurements, engine->Destinations(), engine->GetQuality());

	for (const Destination &destination : engine->Destinations()) {
		if (destination.enabled) {
			views.push_back({destination.platform, destination.vertical});
		}
	}

	setWindowTitle(QTStr("JCStream.Report"));
	resize(1040, 640);

	horizontal = OpenVideo(rehearsal.VideoPath(false));
	vertical = OpenVideo(rehearsal.VideoPath(true));

	auto columns = new QHBoxLayout;
	columns->setSpacing(16);
	columns->addWidget(CreatePlayer(), 3);
	columns->addWidget(CreateFindings(), 2);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	auto open = buttons->addButton(QTStr("JCStream.Report.Open"), QDialogButtonBox::ActionRole);
	open->setEnabled(horizontal || vertical);
	connect(open, &QPushButton::clicked, this, [this]() {
		const bool isVertical = playing.load() == vertical.Get();
		QDesktopServices::openUrl(QUrl::fromLocalFile(engine->GetRehearsal().VideoPath(isVertical)));
	});
	auto repeat = buttons->addButton(QTStr("JCStream.Report.Again"), QDialogButtonBox::ActionRole);
	connect(repeat, &QPushButton::clicked, this, [this]() {
		again = true;
		accept();
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addLayout(columns, 1);
	layout->addWidget(buttons);

	ShowView(0);
}

RehearsalDialog::~RehearsalDialog()
{
	if (display->GetDisplay()) {
		obs_display_remove_draw_callback(display->GetDisplay(), Draw, this);
	}
	display->DestroyDisplay();
	Play(nullptr);
}

QWidget *RehearsalDialog::CreatePlayer()
{
	auto player = new QWidget(this);

	tabs = new QTabBar(player);
	tabs->setExpanding(false);
	if (views.empty()) {
		if (horizontal) {
			views.push_back({QString(), false});
			tabs->addTab(QTStr("JCStream.Format.Horizontal"));
		}
		if (vertical) {
			views.push_back({QString(), true});
			tabs->addTab(QTStr("JCStream.Format.Vertical"));
		}
	} else {
		for (const Destination &destination : engine->Destinations()) {
			if (destination.enabled) {
				tabs->addTab(destination.name);
			}
		}
	}
	connect(tabs, &QTabBar::currentChanged, this, &RehearsalDialog::ShowView);

	display = new OBSQTDisplay(player);
	display->setMinimumSize(320, 240);
	display->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	connect(display, &OBSQTDisplay::DisplayCreated, this,
		[this](OBSQTDisplay *created) { obs_display_add_draw_callback(created->GetDisplay(), Draw, this); });

	note = new QLabel(player);
	note->setWordWrap(true);

	auto layout = new QVBoxLayout(player);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(new QLabel(QTStr("JCStream.Report.Watch"), player));
	layout->addWidget(tabs);
	layout->addWidget(display, 1);
	layout->addWidget(note);
	return player;
}

QWidget *RehearsalDialog::CreateFindings()
{
	const char *summary = "JCStream.Report.Good";
	Verdict verdict = Verdict::Good;
	if (Has(report, Verdict::Bad)) {
		summary = "JCStream.Report.Problem";
		verdict = Verdict::Bad;
	} else if (Has(report, Verdict::Warning)) {
		summary = "JCStream.Report.Improve";
		verdict = Verdict::Warning;
	} else if (Has(report, Verdict::Unknown)) {
		summary = "JCStream.Report.Incomplete";
		verdict = Verdict::Unknown;
	}

	auto content = new QWidget(this);
	auto layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 8, 0);
	layout->setSpacing(12);

	const auto addText = [&](const QString &html) {
		auto label = new QLabel(html, content);
		label->setTextFormat(Qt::RichText);
		label->setWordWrap(true);
		layout->addWidget(label);
	};

	addText(QStringLiteral("<span style='font-size: large; font-weight: bold; color: %1'>%2</span>")
			.arg(Style(verdict).color, QTStr(summary).toHtmlEscaped()));

	for (const Finding &finding : report.findings) {
		const VerdictStyle style = Style(finding.verdict);
		QString html = QStringLiteral("<b><span style='color: %1'>%2</span> %3</b><br>%4")
				       .arg(style.color, QString::fromUtf8(style.mark), finding.title.toHtmlEscaped(),
					    finding.detail.toHtmlEscaped());
		if (!finding.advice.isEmpty()) {
			html += "<br>→ " + finding.advice.toHtmlEscaped();
		}
		addText(html);
	}

	if (report.hasSuggestion) {
		layout->addWidget(CreateSuggestion());
	}
	addText(QStringLiteral("<small>%1</small>").arg(QTStr("JCStream.Report.Upload.Privacy").toHtmlEscaped()));
	layout->addStretch();

	auto scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);
	return scroll;
}

QWidget *RehearsalDialog::CreateSuggestion()
{
	const Measurements &measurements = engine->GetRehearsal().Result();
	const Quality &quality = engine->GetQuality();

	QStringList changes;
	if (measurements.horizontal && report.horizontalKbps != quality.horizontalKbps) {
		changes += QTStr("JCStream.Report.Suggestion.Horizontal").arg(report.horizontalKbps);
	}
	if (measurements.vertical && report.verticalKbps != quality.verticalKbps) {
		changes += QTStr("JCStream.Report.Suggestion.Vertical").arg(report.verticalKbps);
	}
	if (report.automaticEncoder) {
		changes += QTStr("JCStream.Report.Suggestion.Encoder");
	}

	auto box = new QWidget(this);
	auto text = new QLabel(QTStr("JCStream.Report.Suggestion").arg(changes.join(", ")), box);
	text->setWordWrap(true);
	auto apply = new QPushButton(QTStr("JCStream.Report.Suggestion.Apply"), box);
	connect(apply, &QPushButton::clicked, this, [this, text, apply]() {
		const Measurements &measurements = engine->GetRehearsal().Result();
		Quality better = engine->GetQuality();
		if (measurements.horizontal) {
			better.horizontalKbps = report.horizontalKbps;
		}
		if (measurements.vertical) {
			better.verticalKbps = report.verticalKbps;
		}
		if (report.automaticEncoder) {
			better.encoder.clear();
		}
		if (engine->SetQuality(better)) {
			text->setText(QTStr("JCStream.Report.Suggestion.Applied"));
			apply->setEnabled(false);
		}
	});

	auto layout = new QVBoxLayout(box);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(text);
	layout->addWidget(apply);
	return box;
}

void RehearsalDialog::ShowView(int index)
{
	if (index < 0 || index >= (int)views.size()) {
		return;
	}

	const View &view = views[index];
	QString text = QTStr("JCStream.Report.Note");
	if (view.platform == "youtube") {
		text += " " + QTStr("JCStream.Report.Note.YouTube");
	} else if (view.platform == "facebook") {
		text += " " + QTStr("JCStream.Report.Note.Facebook");
	}
	note->setText(text);
	Play(view.vertical ? vertical : horizontal);
}

void RehearsalDialog::Play(obs_source_t *source)
{
	obs_source_t *previous = playing.load();
	if (previous == source) {
		return;
	}
	if (source) {
		obs_source_inc_active(source);
	}
	playing = source;
	if (previous) {
		obs_source_dec_active(previous);
	}
}

void RehearsalDialog::Draw(void *data, uint32_t cx, uint32_t cy)
{
	obs_source_t *source = static_cast<RehearsalDialog *>(data)->playing.load();
	const uint32_t width = source ? obs_source_get_width(source) : 0;
	const uint32_t height = source ? obs_source_get_height(source) : 0;
	if (!width || !height) {
		return;
	}

	int x, y;
	float scale;
	GetScaleAndCenterPos(width, height, cx, cy, x, y, scale);

	const bool previousSrgb = gs_set_linear_srgb(true);
	gs_viewport_push();
	gs_projection_push();
	gs_ortho(0.0f, float(width), 0.0f, float(height), -100.0f, 100.0f);
	gs_set_viewport(x, y, int(scale * float(width)), int(scale * float(height)));
	obs_source_video_render(source);
	gs_projection_pop();
	gs_viewport_pop();
	gs_set_linear_srgb(previousSrgb);
}

} // namespace JCStream
