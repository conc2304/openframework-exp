#include "Particle.h"

void Particle::reset() {
	active = false;
	position = {0.f, 0.f};
	velocity = {0.f, 0.f};
	life = 0.f;
	maxLife = 1.f;
	energy = 1.f;
	collisionStreak = 0;
}
