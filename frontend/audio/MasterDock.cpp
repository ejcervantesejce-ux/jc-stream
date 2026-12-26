#include "MasterDock.hpp"

#include <OBSApp.hpp>

#include <QCheckBox>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_MasterDock.cpp"

namespace JCStream {

namespace {

constexpr int readInterval = 100;
constexpr double barMin = -40.0;
constexpr double barMax = 0.0;
/** Below this there is nobody speaking. */
constexpr double quiet = -45.0;

const QColor lowColor(116, 192, 252);
const QColor goodColor(81, 207, 102);
const QColor highColor(255, 107, 107);

QString Number(double lufs)
{
	return lufs > JC_SILENCE ? QStringLiteral("−%1").arg(-lufs, 0, 'f', 1) : QStringLiteral("—");
}

} // namespace

LoudnessBar::LoudnessBar(QWidget *parent) : QWidget(parent)
{
	setMinimumSize(120, 30);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setToolTip(QTStr("JCStream.Master.Help"));
}

QColor LoudnessBar::ColorOf(double lufs)
{
	return lufs > high ? highColor : (lufs < low ? lowColor : goodColor);
}

void LoudnessBar::SetLoudness(double newLufs)
{
	lufs = newLufs;
	update();
}

void LoudnessBar::paintEvent(QPaintEvent *)
{
	const auto xOf = [this](double value) {
		return std::clamp((value - barMin) / (barMax - barMin), 0.0, 1.0) * width();
	};
	constexpr double barHeight = 14.0;

	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(QColor(18, 21, 28));
	painter.drawRoundedRect(QRectF(0, 0, width(), barHeight), 4, 4);
	QColor zone = goodColor;
	zone.setAlpha(70);
	painter.fillRect(QRectF(xOf(low), 0, xOf(high) - xOf(low), barHeight), zone);
	painter.setBrush(ColorOf(lufs));
	painter.drawRoundedRect(QRectF(0, 3, xOf(lufs), barHeight - 6), 3, 3);

	QFont small = font();
	small.setPointSizeF(std::max(7.0, small.pointSizeF() * 0.8));
	painter.setFont(small);
	painter.setPen(palette().color(QPalette::WindowText));
	for (double mark : {-30.0, low, high}) {
		painter.drawText(QRectF(xOf(mark) - 20, barHeight, 40, height() - barHeight), Qt::AlignCenter,
				 QStringLiteral("−%1").arg(-mark));
	}
}

MasterDock::MasterDock(QWidget *parent, MasterAudio *master_) : QWidget(parent), master(master_)
{
	auto layout = new QVBoxLayout(this);

	state = new QLabel(this);
	QFont big = state->font();
	big.setBold(true);
	big.setPointSizeF(big.pointSizeF() * 1.5);
	state->setFont(big);
	value = new QLabel(this);
	value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	auto top = new QHBoxLayout;
	top->addWidget(state, 1);
	top->addWidget(value);
	layout->addLayout(top);

	bar = new LoudnessBar(this);
	layout->addWidget(bar);

	average = new QLabel(this);
	average->setToolTip(QTStr("JCStream.Master.Average.Help"));
	auto restart = new QPushButton(QTStr("JCStream.Master.Restart"), this);
	connect(restart, &QPushButton::clicked, this, [this]() { master->RestartAverage(); });
	auto averageRow = new QHBoxLayout;
	averageRow->addWidget(average, 1);
	averageRow->addWidget(restart);
	layout->addLayout(averageRow);

	auto protect = new QCheckBox(QTStr("JCStream.Master.Protect"), this);
	protect->setToolTip(QTStr("JCStream.Master.Protect.Help"));
	protect->setChecked(master->Protects());
	connect(protect, &QCheckBox::toggled, this, [this](bool on) { master->SetProtects(on); });
	layout->addWidget(protect);

	limiter = new QLabel(this);
	limiter->setWordWrap(true);
	layout->addWidget(limiter);
	layout->addStretch();

	timer.setInterval(readInterval);
	connect(&timer, &QTimer::timeout, this, &MasterDock::Read);
	timer.start();
	Read();
}

void MasterDock::Read()
{
	const MasterAudio::Levels levels = master->Read();
	const double lufs = levels.shortTerm;

	const char *text = lufs < quiet                ? "JCStream.Master.Quiet"
			   : lufs < LoudnessBar::low   ? "JCStream.Master.Low"
			   : lufs <= LoudnessBar::high ? "JCStream.Master.Good"
						       : "JCStream.Master.High";
	state->setText(QTStr(text));
	/* The theme has priority over a palette. */
	const QString style = lufs < quiet ? QString()
					   : QStringLiteral("color: %1;").arg(LoudnessBar::ColorOf(lufs).name());
	if (state->styleSheet() != style) {
		state->setStyleSheet(style);
	}

	value->setText(QStringLiteral("%1 LUFS").arg(Number(lufs)));
	bar->SetLoudness(lufs);
	average->setText(QTStr("JCStream.Master.Average").arg(Number(levels.integrated)));

	/* Goes back slowly, or a drum hit could not be read. */
	shownGain = std::min(levels.limiter, shownGain * 0.93);
	limiter->setText(!master->Protects() ? QTStr("JCStream.Master.Limiter.Off")
			 : shownGain < -6.0  ? QTStr("JCStream.Master.Limiter.TooMuch").arg(-shownGain, 0, 'f', 0)
			 : shownGain < -0.1  ? QTStr("JCStream.Master.Limiter.Working").arg(-shownGain, 0, 'f', 1)
					     : QTStr("JCStream.Master.Limiter.Idle"));
}

} // namespace JCStream
