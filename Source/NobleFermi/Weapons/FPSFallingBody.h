#pragma once

#include "CoreMinimal.h"

class AActor;

/** Lets something fall that has no collision of its own: a gun out of a dead hand, an empty magazine. */
namespace FPSFallingBody
{
	/**
	 * Puts an invisible box around the actor and lets that fall, with everything attached to the actor's root. Shape is in the
	 * space of the root (without its scale). It lands on the world and goes through people, bodies, bullets and the camera.
	 * Each PC does this by itself: it only looks good, nobody can pick it up.
	 */
	void Start(AActor& Actor, const FBox& Shape, float Kilos, const FVector& Velocity, float SpinDegrees);
}
