#include "Stage.hpp"
#include "Look.hpp"

#include <multistream/VerticalDock.hpp>
#include <widgets/OBSQTDisplay.hpp>

#include <OBSApp.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QWindow>

#include <algorithm>

#include "moc_Stage.cpp"

namespace JCStream {

namespace {

constexpr int headerHeight = 28;
/** Width of the frame around each picture. */
constexpr int frame = 3;
constexpr int gap = 14;
constexpr int sendWidth = 118;
constexpr double wide = 16.0 / 9.0;
constexpr double tall = 9.0 / 16.0;

QWidget *Header(QWidget *parent, QLabel *&pill, QLabel *&text)
{
	auto header = new QWidget(parent);
	pill = Look::Label(header, "strong");
	text = Look::Label(header, "muted");
	auto layout = new QHBoxLayout(header);
	layout->setContentsMargins(0, 0, 0, 4);
	layout->setSpacing(8);
	layout->addWidget(pill);
	layout->addWidget(text, 1);
	return header;
}

} // namespace

Stage::Stage(QWidget *parent, QWidget *horizontal_, VerticalDock *vertical_)
	: QWidget(parent),
	  horizontal(horizontal_),
	  vertical(vertical_)
{
	horizontal->setParent(this);
	horizontal->show();
	vertical->setParent(this);
	vertical->show();

	horizontalHeader = Header(this, pill, horizontalText);
	programHeader = Header(this, programPill, programText);
	programPill->setText(QTStr("JCStream.Studio.OnAir"));
	programHeader->hide();

	verticalText = Look::Button(this, "foot", QString(), "sliders-horizontal");
	verticalText->setToolTip(QTStr("JCStream.Studio.Vertical.Help"));
	verticalText->setStyleSheet("text-align: left; padding: 0 4px;");
	connect(verticalText, &QPushButton::clicked, this, [this]() {
		vertical->ShowControls(verticalText->mapToGlobal(QPoint(0, verticalText->height())));
	});

	for (QWidget *ancestor = parent; ancestor && !ancestor->isWindow(); ancestor = ancestor->parentWidget()) {
		ancestor->installEventFilter(this);
	}

	setMinimumSize(480, 150);
	SetLive(false);
}

void Stage::SetProgram(QWidget *newProgram, QWidget *newSend)
{
	program = newProgram;
	send = newSend;
	if (program) {
		program->setParent(this);
		program->show();
	}
	if (send) {
		send->setParent(this);
		send->show();
	}
	programHeader->setVisible(program != nullptr);
	SetLive(live);
	Arrange();
}

void Stage::SetLive(bool newLive)
{
	live = newLive;
	if (program) {
		Look::SetKind(pill, "strong");
		pill->setText(QTStr("JCStream.Studio.Preview"));
	} else {
		Look::SetKind(pill, live ? "air" : "strong");
		pill->setText(QTStr(live ? "JCStream.Studio.OnAir" : "JCStream.Studio.WillLook"));
	}
	Look::SetKind(programPill, live ? "air" : "strong");
	programPill->setText(QTStr(live ? "JCStream.Studio.OnAir" : "JCStream.Studio.WillLook"));
	update();
}

void Stage::SetVerticalText(const QString &text)
{
	verticalText->setText(text);
}

void Stage::SetSceneNames(const QString &previewName, const QString &programName)
{
	horizontalText->setText(previewName);
	programText->setText(programName);
}

int Stage::HeightFor(int width) const
{
	const int fixed = program ? gap * 3 + sendWidth + frame * 6 : gap + frame * 4;
	const double ratios = program ? wide * 2 + tall : wide + tall;
	return (int)((width - fixed) / ratios) + headerHeight + frame * 2;
}

void Stage::Arrange()
{
	const int height = std::max(std::min(this->height(), HeightFor(width())) - headerHeight - frame * 2, 40);
	const QSize big((int)(height * wide), height);
	const QSize small((int)(height * tall), height);

	int total = big.width() + small.width() + frame * 4 + gap;
	if (program) {
		total += big.width() + frame * 2 + sendWidth + gap * 2;
	}

	const int top = (this->height() - height - headerHeight - frame * 2) / 2 + headerHeight + frame;
	int x = (width() - total) / 2 + frame;

	horizontalRect = QRect(QPoint(x, top), big);
	x = horizontalRect.right() + 1 + frame + gap;
	if (program) {
		if (send) {
			send->setGeometry(x, top - frame, sendWidth, height + frame * 2);
		}
		x += sendWidth + gap + frame;
		programRect = QRect(QPoint(x, top), big);
		x = programRect.right() + 1 + frame + gap;
		program->setGeometry(programRect);
		programHeader->setGeometry(programRect.left() - frame, top - frame - headerHeight, big.width(),
					   headerHeight);
	}
	x += frame;
	verticalRect = QRect(QPoint(x, top), small);

	horizontal->setGeometry(horizontalRect);
	vertical->setGeometry(verticalRect);
	horizontalHeader->setGeometry(horizontalRect.left() - frame, top - frame - headerHeight, big.width(),
				      headerHeight);
	verticalText->setGeometry(verticalRect.left() - frame, top - frame - headerHeight,
				  width() - verticalRect.left() + frame, headerHeight - 4);
	update();
	QMetaObject::invokeMethod(this, &Stage::PlacePictures, Qt::QueuedConnection);
}

void Stage::PlacePictures()
{
	/* Qt does not always move the native window of a display when one of its ancestors moves. */
	for (OBSQTDisplay *display : findChildren<OBSQTDisplay *>()) {
		QWindow *window = display->windowHandle();
		const QWidget *ancestor = display->nativeParentWidget();
		if (!window || !ancestor || !display->isVisible()) {
			continue;
		}
		const QRect place(display->mapTo(ancestor, QPoint()), display->size());
		if (window->geometry() != place) {
			window->setGeometry(place);
		}
	}
}

bool Stage::event(QEvent *event)
{
	const bool result = QWidget::event(event);
	switch (event->type()) {
	case QEvent::Move:
	case QEvent::Resize:
	case QEvent::Show:
	case QEvent::LayoutRequest:
		QMetaObject::invokeMethod(this, &Stage::PlacePictures, Qt::QueuedConnection);
		break;
	default:
		break;
	}
	return result;
}

bool Stage::eventFilter(QObject *object, QEvent *event)
{
	if (event->type() == QEvent::Move || event->type() == QEvent::Resize) {
		QMetaObject::invokeMethod(this, &Stage::PlacePictures, Qt::QueuedConnection);
	}
	return QWidget::eventFilter(object, event);
}

void Stage::resizeEvent(QResizeEvent *)
{
	Arrange();
}

void Stage::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	const auto draw = [&painter](const QRect &picture, const QColor &color) {
		painter.setBrush(color);
		painter.drawRoundedRect(picture.adjusted(-frame, -frame, frame, frame), 5, 5);
		painter.fillRect(picture, Look::window);
	};
	const QColor outside = live ? Look::air : Look::line;
	draw(horizontalRect, program ? Look::gold : outside);
	draw(verticalRect, outside);
	if (program) {
		draw(programRect, outside);
	}
}

} // namespace JCStream
