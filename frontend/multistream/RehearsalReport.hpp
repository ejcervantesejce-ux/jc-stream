#pragma once

#include <QString>

#include <vector>

namespace JCStream {

struct Destination;
struct Quality;

/** What was measured while rehearsing. */
struct Measurements {
	int seconds = 0;
	/** Upload speed: negative if there was no time to measure it, 0 if it failed. */
	int uploadKbps = -1;

	bool horizontal = false;
	bool vertical = false;
	/** Output size of the horizontal format. */
	int width = 0;
	int height = 0;
	double fps = 0.0;

	/** Percentage of frames that the computer could not draw or encode in time. */
	double lateFrames = 0.0;
	double skippedFrames = 0.0;
	bool softwareEncoder = false;
	bool hardwareAvailable = false;

	/** Highest peak of the two loudest channels, in dBFS. Above 0 the sound is distorted. */
	double leftPeak = -100.0;
	double rightPeak = -100.0;
	/** Average level of the parts that are not silent, in dBFS. */
	double level = -100.0;
	double clippedPercent = 0.0;

	/** Set if the recording failed. */
	QString error;
};

enum class Verdict { Good, Warning, Bad, Unknown };

/** One line of the report, already translated. */
struct Finding {
	Verdict verdict;
	QString title;
	QString detail;
	/** How to improve it. Empty if there is nothing to do. */
	QString advice;
};

struct Report {
	std::vector<Finding> findings;
	/** The settings that would work better. Only if they differ from the current ones. */
	bool hasSuggestion = false;
	int horizontalKbps = 0;
	int verticalKbps = 0;
	bool automaticEncoder = false;
};

/** Upload that the enabled destinations need together. With none, one of each rehearsed format. */
int NeededKbps(const std::vector<Destination> &destinations, const Quality &quality, bool horizontal, bool vertical);

Report Review(const Measurements &measurements, const std::vector<Destination> &destinations, const Quality &quality);

} // namespace JCStream
