#pragma once

/// Grout flow channels and attraction hints (Phase 4). Dimensions are simulation-space (fixed grid).
class GroutField {
public:
	void setup(int width, int height);
	void clear();

private:
	int w = 0;
	int h = 0;
};
