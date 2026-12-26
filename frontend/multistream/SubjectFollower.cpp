#include "SubjectFollower.hpp"

#include <algorithm>
#include <cmath>

namespace JCStream {

namespace {

/* After this long without seeing the person, anyone else will do. */
constexpr float maxUnseen = 3.0f;
/* A detection fails now and then, which does not mean that the person left. */
constexpr float briefly = 1.0f;
/* A fade between scenes hides a jump of the picture for about this long. */
constexpr float maxJumpTime = 0.5f;
/* Fastest that someone walks, in face heights per second. */
constexpr float maxWalk = 5.0f;
/* And in widths of the program per second, for the close-ups. */
constexpr float maxSpeed = 0.35f;
/* The program is usually 16:9, and the height of a face is a fraction of its height. */
constexpr float heightToWidth = 9.0f / 16.0f;

/* How far from the center the person can be before the picture moves, and when
 * it stops. Fractions of the vertical picture. */
constexpr float startDistance = 0.08f;
constexpr float stopDistance = 0.015f;
/* Seconds that the picture takes to reach the person, more or less. */
constexpr float smoothTime = 0.5f;
/* Seconds of its walk that the picture aims ahead of the person, to not fall behind. */
constexpr float leadTime = 0.2f;

/* How much each new position corrects the previous estimate. */
constexpr float positionGain = 0.8f;
constexpr float speedGain = 0.5f;

} // namespace

const Face *SubjectFollower::Choose(const std::vector<Face> &faces, float preferred) const
{
	const Face *best = nullptr;
	float bestDistance = 0.0f;

	if (subject) {
		for (const Face &face : faces) {
			const float ratio = face.height / subject->height;
			const float reach = std::max(face.height, subject->height) * heightToWidth *
					    (1.0f + maxWalk * std::min(unseen, maxUnseen));
			const float distance = std::abs(face.x - subject->x);
			if (ratio < 0.5f || ratio > 2.0f || distance > reach) {
				continue;
			}
			if (!best || distance < bestDistance) {
				best = &face;
				bestDistance = distance;
			}
		}
		if (best || unseen < maxUnseen) {
			return best;
		}
	}

	/* The closest one, leaving out the audience in the background. */
	float tallest = 0.0f;
	for (const Face &face : faces) {
		tallest = std::max(tallest, face.height);
	}
	for (const Face &face : faces) {
		const float distance = std::abs(face.x - preferred);
		if (face.height >= tallest * 0.5f && (!best || distance < bestDistance)) {
			best = &face;
			bestDistance = distance;
		}
	}
	return best;
}

void SubjectFollower::Update(const std::vector<Face> &faces, float age, float preferred)
{
	const Face *chosen = Choose(faces, preferred);
	if (!chosen) {
		return;
	}

	const float now = chosen->x + subjectSpeed * age;
	const float error = now - (subject ? subject->x : now);
	/* It is someone else, or the same person after a while: the speed says nothing. */
	const bool restart = !subject || unseen > briefly;

	if (restart) {
		subject = *chosen;
		subjectSpeed = 0.0f;
	} else {
		const float interval = std::max(unseen, 0.05f);
		const float x = subject->x + error * positionGain;
		const float limit = std::min(maxWalk * chosen->height * heightToWidth, maxSpeed);
		subjectSpeed = std::clamp(subjectSpeed + error * speedGain / interval, -limit, limit);
		subject = *chosen;
		subject->x = x;
	}
	unseen = 0.0f;

	if (jumpTime > 0.0f) {
		Place(subject->x);
		jumpTime = 0.0f;
	}
}

void SubjectFollower::Tick(float seconds, float visible)
{
	seconds = std::clamp(seconds, 0.0f, 0.1f);
	jumpTime -= seconds;
	if (!subject || seconds == 0.0f) {
		return;
	}

	unseen += seconds;
	if (unseen > briefly) {
		subjectSpeed = 0.0f;
	}
	/* Between images, the person keeps walking. */
	subject->x = std::clamp(subject->x + subjectSpeed * seconds, 0.0f, 1.0f);

	/* At the edges of the program there is nothing else to show. */
	const float margin = std::min(visible, 1.0f) * 0.5f;
	center = std::clamp(center, margin, 1.0f - margin);
	const float distance = std::abs(std::clamp(subject->x, margin, 1.0f - margin) - center);
	if (!moving && distance > startDistance * visible) {
		moving = true;
	} else if (moving && distance < stopDistance * visible && std::abs(speed) < stopDistance * visible) {
		moving = false;
		speed = 0.0f;
	}
	if (!moving) {
		return;
	}

	/* Critically damped spring. */
	const float target = std::clamp(subject->x + subjectSpeed * leadTime, margin, 1.0f - margin);
	const float omega = 2.0f / smoothTime;
	const float decay = std::exp(-omega * seconds);
	const float offset = center - target;
	const float push = (speed + omega * offset) * seconds;
	speed = (speed - omega * push) * decay;
	center = std::clamp(target + (offset + push) * decay, margin, 1.0f - margin);
}

void SubjectFollower::Appear()
{
	jumpTime = maxJumpTime;
	/* The person may be anywhere by now. */
	unseen = maxUnseen;
	subjectSpeed = 0.0f;
}

void SubjectFollower::Place(float newCenter)
{
	center = newCenter;
	speed = 0.0f;
	moving = false;
}

void SubjectFollower::Forget()
{
	subject.reset();
	subjectSpeed = 0.0f;
	unseen = 0.0f;
}

bool SubjectFollower::SeesSubject() const
{
	return subject && unseen < briefly;
}

} // namespace JCStream
