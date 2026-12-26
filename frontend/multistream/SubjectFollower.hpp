#pragma once

#include "FaceFinder.hpp"

#include <optional>
#include <vector>

namespace JCStream {

/**
 * Decides which face to follow, and moves the center of the picture towards it
 * the way a camera operator would: still while the person barely moves, and
 * without jerks when they walk. If the face is lost, for example because the
 * person turned around, the picture stays where it was.
 *
 * The positions are fractions of the width of the program.
 */
class SubjectFollower {
	std::optional<Face> subject;
	/** Speed of the subject, in widths per second. */
	float subjectSpeed = 0.0f;
	/** Seconds since the subject was seen. */
	float unseen = 0.0f;

	float center = 0.5f;
	float speed = 0.0f;
	bool moving = false;
	/** While it lasts, the face found goes straight to the center, without a visible movement. */
	float jumpTime = 0.0f;

	const Face *Choose(const std::vector<Face> &faces, float preferred) const;

public:
	/**
	 * @param faces found in an image of the program
	 * @param age seconds since that image
	 * @param preferred where to look for someone when nobody is being followed
	 */
	void Update(const std::vector<Face> &faces, float age, float preferred);
	/**
	 * Moves the center. Call it once per frame.
	 *
	 * @param visible width of the vertical picture
	 */
	void Tick(float seconds, float visible);
	/** Forgets the person, to choose the one closest to the preferred position. */
	void Forget();
	/** The scene is going to appear, so the movement would not be noticed. */
	void Appear();
	/** Puts the center there at once. */
	void Place(float center);

	/** Whether someone has been found since the last time it was forgotten. */
	bool HasSubject() const { return subject.has_value(); }
	/** Whether the person is being seen right now. */
	bool SeesSubject() const;
	float Center() const { return center; }
};

} // namespace JCStream
