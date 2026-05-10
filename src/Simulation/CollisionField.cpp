#include "CollisionField.h"

void CollisionField::setup(int width, int height) {
	w = width;
	h = height;
}

void CollisionField::clear() {
	w = 0;
	h = 0;
}
