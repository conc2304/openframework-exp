#pragma once

/// Stone obstacle field derived from the mask (Phase 3). Width/height are simulation-space (fixed grid).
class CollisionField {
public:
	void setup(int width, int height);
	void clear();

private:
	int w = 0;
	int h = 0;
};
