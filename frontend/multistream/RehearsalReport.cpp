#include "RehearsalReport.hpp"
#include "MultistreamEngine.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <algorithm>
#include <cmath>

namespace JCStream {

namespace {

/* A connection is never steady, so the video should not use all of it. */
constexpr double comfortableUpload = 1.5;
constexpr double minimumUpload = 1.15;

/* Under the low ones the image is visibly worse. The good ones are the defaults
 * of the app, inside the ranges that Facebook, Instagram and YouTube publish. */
constexpr int lowHorizontalKbps = 4000;
constexpr int goodHorizontalKbps = 6000;
constexpr int lowVerticalKbps = 2250;
constexpr int goodVerticalKbps = 4000;
constexpr int bitrateStep = 250;

/* Less than this says little about how smooth the video will be. */
constexpr int shortestSeconds = 8;

QString Megabits(int kbps)
{
	return QString::number(kbps / 1000.0, 'f', 1);
}

Finding ReviewSound(const Measurements &m)
{
	Finding finding{Verdict::Good, QTStr("JCStream.Report.Sound"), QTStr("JCStream.Report.Sound.Good"), {}};
	const double peak = std::max(m.leftPeak, m.rightPeak);

	if (peak < -60.0) {
		finding.verdict = Verdict::Bad;
		finding.detail = QTStr("JCStream.Report.Sound.None");
		finding.advice = QTStr("JCStream.Report.Sound.None.Advice");
	} else if (m.clippedPercent >= 0.5) {
		finding.verdict = Verdict::Bad;
		finding.detail = QTStr("JCStream.Report.Sound.Distorted");
		finding.advice = QTStr("JCStream.Report.Sound.Distorted.Advice");
	} else if (std::abs(m.leftPeak - m.rightPeak) > 30.0) {
		finding.verdict = Verdict::Bad;
		finding.detail = QTStr("JCStream.Report.Sound.OneSide");
		finding.advice = QTStr("JCStream.Report.Sound.OneSide.Advice");
	} else if (m.level < -35.0) {
		finding.verdict = Verdict::Warning;
		finding.detail = QTStr("JCStream.Report.Sound.Low");
		finding.advice = QTStr("JCStream.Report.Sound.Low.Advice");
	}
	return finding;
}

Finding ReviewFluency(const Measurements &m)
{
	Finding finding{Verdict::Good, QTStr("JCStream.Report.Fluency"), QTStr("JCStream.Report.Fluency.Good"), {}};
	if (m.seconds < shortestSeconds) {
		finding.verdict = Verdict::Unknown;
		finding.detail = QTStr("JCStream.Report.Fluency.Short");
		finding.advice = QTStr("JCStream.Report.Short.Advice");
		return finding;
	}

	const double worst = std::max(m.lateFrames, m.skippedFrames);
	if (worst < 1.0) {
		return finding;
	}

	finding.verdict = worst < 5.0 ? Verdict::Warning : Verdict::Bad;
	finding.detail = QTStr("JCStream.Report.Fluency.Lost").arg(worst, 0, 'f', 1);
	if (m.lateFrames >= m.skippedFrames) {
		finding.advice = QTStr(m.fps > 31.0 ? "JCStream.Report.Fluency.Draw.Advice"
						    : "JCStream.Report.Fluency.Draw30.Advice");
	} else if (m.softwareEncoder && m.hardwareAvailable) {
		finding.advice = QTStr("JCStream.Report.Fluency.Encoder.Advice");
	} else {
		finding.advice = QTStr("JCStream.Report.Fluency.Busy.Advice");
	}
	return finding;
}

Finding ReviewUpload(const Measurements &m, int needed)
{
	Finding finding{Verdict::Good, QTStr("JCStream.Report.Upload"), {}, {}};
	if (m.uploadKbps <= 0) {
		finding.verdict = Verdict::Unknown;
		finding.detail =
			QTStr(m.uploadKbps < 0 ? "JCStream.Report.Upload.Short" : "JCStream.Report.Upload.Failed");
		finding.advice = QTStr(m.uploadKbps < 0 ? "JCStream.Report.Short.Advice"
							: "JCStream.Report.Upload.Failed.Advice");
		return finding;
	}

	finding.detail = QTStr("JCStream.Report.Upload.Measured").arg(Megabits(m.uploadKbps), Megabits(needed));
	if (m.uploadKbps < needed * comfortableUpload) {
		finding.verdict = m.uploadKbps < needed * minimumUpload ? Verdict::Bad : Verdict::Warning;
		finding.advice = QTStr("JCStream.Report.Upload.Low.Advice");
	}
	return finding;
}

Finding ReviewImage(const QString &title, const QString &size, double fps, int kbps, bool low)
{
	Finding finding{Verdict::Good, title, {}, {}};
	finding.detail = QTStr("JCStream.Report.Image.Detail")
				 .arg(size, QString::number(std::lround(fps)), QString::number(kbps));
	if (low) {
		finding.verdict = Verdict::Warning;
		finding.advice = QTStr("JCStream.Report.Image.Low.Advice");
	}
	return finding;
}

/* Rounded down, so that the total stays within the connection. */
int Scale(int kbps, double factor, int minimum)
{
	const int scaled = (int)(kbps * factor) / bitrateStep * bitrateStep;
	return std::max(scaled, std::min(kbps, minimum));
}

} // namespace

int NeededKbps(const std::vector<Destination> &destinations, const Quality &quality, bool horizontal, bool vertical)
{
	int total = 0;
	for (const Destination &destination : destinations) {
		if (destination.enabled) {
			total += (destination.vertical ? quality.verticalKbps : quality.horizontalKbps) +
				 quality.audioKbps;
		}
	}
	if (total) {
		return total;
	}
	return (horizontal ? quality.horizontalKbps + quality.audioKbps : 0) +
	       (vertical ? quality.verticalKbps + quality.audioKbps : 0);
}

Report Review(const Measurements &m, const std::vector<Destination> &destinations, const Quality &quality)
{
	Report report;
	if (!m.error.isEmpty()) {
		report.findings.push_back({Verdict::Bad, QTStr("JCStream.Report.Recording"), m.error,
					   QTStr("JCStream.Report.Recording.Advice")});
	}

	const bool smallCanvas = m.height < 720;
	const bool lowHorizontal = quality.horizontalKbps < lowHorizontalKbps;
	const bool lowVertical = quality.verticalKbps < lowVerticalKbps;
	if (m.horizontal) {
		report.findings.push_back(ReviewImage(QTStr("JCStream.Report.Image.Horizontal"),
						      QStringLiteral("%1 × %2").arg(m.width).arg(m.height), m.fps,
						      quality.horizontalKbps, lowHorizontal));
		if (smallCanvas) {
			report.findings.back().verdict = Verdict::Warning;
			report.findings.back().advice = QTStr("JCStream.Report.Image.Small.Advice");
		}
	}
	if (m.vertical) {
		report.findings.push_back(
			ReviewImage(QTStr("JCStream.Report.Image.Vertical"),
				    QStringLiteral("%1 × %2").arg(quality.verticalWidth).arg(quality.VerticalHeight()),
				    m.fps, quality.verticalKbps, lowVertical));
	}

	report.findings.push_back(ReviewSound(m));
	report.findings.push_back(ReviewFluency(m));

	const int needed = NeededKbps(destinations, quality, m.horizontal, m.vertical);
	report.findings.push_back(ReviewUpload(m, needed));

	Quality better = quality;
	if (m.horizontal && lowHorizontal) {
		better.horizontalKbps = goodHorizontalKbps;
	}
	if (m.vertical && lowVertical) {
		better.verticalKbps = goodVerticalKbps;
	}
	if (m.uploadKbps > 0) {
		const int betterNeeded = NeededKbps(destinations, better, m.horizontal, m.vertical);
		const double factor = m.uploadKbps / comfortableUpload / betterNeeded;
		if (factor < 1.0) {
			better.horizontalKbps = Scale(better.horizontalKbps, factor, lowHorizontalKbps);
			better.verticalKbps = Scale(better.verticalKbps, factor, lowVerticalKbps);
		}
	} else {
		/* Asking for more without knowing the speed could make things worse. */
		better = quality;
	}
	report.horizontalKbps = better.horizontalKbps;
	report.verticalKbps = better.verticalKbps;

	report.automaticEncoder = !quality.encoder.isEmpty() && m.softwareEncoder && m.hardwareAvailable &&
				  m.skippedFrames >= 1.0;
	report.hasSuggestion = report.automaticEncoder ||
			       (m.horizontal && better.horizontalKbps != quality.horizontalKbps) ||
			       (m.vertical && better.verticalKbps != quality.verticalKbps);

	/* Lowering the quality is not enough: some platform has to go, or the connection has to improve. */
	if (m.uploadKbps > 0 &&
	    m.uploadKbps < NeededKbps(destinations, better, m.horizontal, m.vertical) * minimumUpload) {
		report.findings.back().advice = QTStr("JCStream.Report.Upload.TooLow.Advice");
	}
	return report;
}

} // namespace JCStream
