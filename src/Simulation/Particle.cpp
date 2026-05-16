#include "Particle.h"

void Particle::reset() {
	active = false;
	position = {0.f, 0.f};
	velocity = {0.f, 0.f};
	life = 0.f;
	maxLife = 1.f;
	energy = 1.f;
	collisionStreak = 0;
	colorSeed = 0.f;
	spawnRegionId = 0;
	spawnColor = {1.f, 1.f, 1.f, 1.f};
	collisionEnergy = 0.f;
	cachedWetnessColor = {70.f / 255.f, 190.f / 255.f, 1.f};
}
