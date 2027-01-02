#include "VerticalDock.hpp"
#include "MultistreamEngine.hpp"

#include <OBSApp.hpp>
#include <utility/display-helpers.hpp>
#include <widgets/OBSQTDisplay.hpp>

#include <QComboBox>
#include <QLabel>
#include <QSlider>
#include <QVBoxLayout>

#include "moc_VerticalDock.cpp"

namespace JCStream {

VerticalDock::VerticalDock(QWidget *parent, MultistreamEngine *engine_, bool compact)
	: QWidget(parent),
	  engine(engine_),
	  canvas(engine_->Canvas())
{
	preview = new OBSQTDisplay(this);
	preview->setMinimumSize(compact ? QSize(40, 70) : QSize(120, 160));
	preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	connect(preview, &OBSQTDisplay::DisplayCreated, this,
		[this](OBSQTDisplay *display) { obs_display_add_draw_callback(display->GetDisplay(), Draw, this); });

	framing = new QComboBox(this);
	framing->addItem(QTStr("JCStream.Vertical.Crop"), (int)Framing::Crop);
	framing->addItem(QTStr("JCStream.Vertical.Follow"), (int)Framing::Follow);
	framing->addItem(QTStr("JCStream.Vertical.Fit"), (int)Framing::Fit);
	framing->setCurrentIndex(framing->findData((int)engine->GetFraming()));
	framing->setAccessibleName(QTStr("JCStream.Vertical.Framing"));

	position = new QSlider(Qt::Horizontal, this);
	position->setRange(0, 100);
	position->setValue(qRound(engine->CropPosition() * 100));
	position->setAccessibleName(QTStr("JCStream.Vertical.Position"));

	subject = new QLabel(this);
	subject->setWordWrap(true);
	subjectTimer.setInterval(500);
	connect(&subjectTimer, &QTimer::timeout, this, &VerticalDock::UpdateSubject);

	connect(framing, &QComboBox::currentIndexChanged, this, &VerticalDock::ApplyFraming);
	connect(position, &QSlider::valueChanged, this, &VerticalDock::ApplyFraming);

	auto layout = new QVBoxLayout(this);
	QVBoxLayout *controls = layout;
	if (compact) {
		layout->setContentsMargins(0, 0, 0, 0);
		popup = new QFrame(this);
		popup->hide();
		popup->setMinimumWidth(300);
		controls = new QVBoxLayout(popup);
		controls->setContentsMargins(14, 12, 14, 12);
	} else {
		layout->setContentsMargins(4, 4, 4, 4);
	}
	layout->addWidget(preview, 1);
	controls->addWidget(framing);
	controls->addWidget(position);
	controls->addWidget(subject);

	UpdateControls();
}

VerticalDock::~VerticalDock()
{
	if (preview->GetDisplay()) {
		obs_display_remove_draw_callback(preview->GetDisplay(), Draw, this);
	}
	preview->DestroyDisplay();
}

void VerticalDock::ShowControls(const QPoint &position)
{
	if (popup) {
		/* A popup that exists before the window is shown would give a native window to all of its
		 * ancestors, and the previews would be drawn out of place. */
		if (!popup->isWindow()) {
			popup->setParent(this, Qt::Popup);
		}
		popup->move(position);
		popup->show();
	}
}

void VerticalDock::ApplyFraming()
{
	engine->SetFraming((Framing)framing->currentData().toInt(), position->value() / 100.0);
	UpdateControls();
}

void VerticalDock::UpdateControls()
{
	const Framing current = engine->GetFraming();
	const bool follow = current == Framing::Follow;

	position->setEnabled(current != Framing::Fit);
	position->setToolTip(QTStr(follow ? "JCStream.Vertical.Follow.Position" : "JCStream.Vertical.Position"));

	subject->setVisible(follow);
	if (follow) {
		UpdateSubject();
		subjectTimer.start();
	} else {
		subjectTimer.stop();
	}
}

void VerticalDock::UpdateSubject()
{
	subject->setText(
		QTStr(engine->SeesSubject() ? "JCStream.Vertical.Follow.Seen" : "JCStream.Vertical.Follow.NotSeen"));
}

void VerticalDock::Draw(void *data, uint32_t cx, uint32_t cy)
{
	auto dock = static_cast<VerticalDock *>(data);

	obs_video_info ovi;
	if (!obs_canvas_get_video_info(dock->canvas, &ovi)) {
		return;
	}

	int x, y;
	float scale;
	GetScaleAndCenterPos(ovi.base_width, ovi.base_height, cx, cy, x, y, scale);

	gs_viewport_push();
	gs_projection_push();
	gs_ortho(0.0f, float(ovi.base_width), 0.0f, float(ovi.base_height), -100.0f, 100.0f);
	gs_set_viewport(x, y, int(scale * float(ovi.base_width)), int(scale * float(ovi.base_height)));
	obs_render_canvas_texture_src_color_only(dock->canvas);
	gs_projection_pop();
	gs_viewport_pop();
}

} // namespace JCStream
