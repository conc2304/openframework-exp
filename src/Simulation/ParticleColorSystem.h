#pragma once

#include "ofMain.h"
#include <vector>

class Particle;

// ── Color gradient ────────────────────────────────────────────────────────────

struct ColorStop {
    float t = 0.f;        // position along gradient [0..1]
    ofFloatColor color = ofFloatColor(1.f, 1.f, 1.f, 1.f);
};

struct ColorGradient {
    std::vector<ColorStop> stops;

    ofFloatColor sample(float t) const;
    bool empty() const { return stops.empty(); }

    // Build from/to JSON array: [{t, r, g, b, a}, ...]  (all floats 0–1)
    static ColorGradient fromJson(const ofJson & j);
    ofJson toJson() const;
};

// ── Tunable block ─────────────────────────────────────────────────────────────

struct ParticleColorTunables {
    bool enabled = false;   // false = no-op; existing ParticleDrawStyle tint applies

    // Spawn
    bool spawnEnabled = true;
    float spawnWeight = 1.f;
    float spawnVariation = 0.5f;  // ±random offset on colorSeed when sampling
    ColorGradient spawnGradient;

    // Lifetime
    bool lifetimeEnabled = false;
    float lifetimeWeight = 0.5f;
    ColorGradient lifetimeGradient;

    // Velocity / speed
    bool velocityEnabled = false;
    float velocityWeight = 0.5f;
    float speedMin = 0.f;
    float speedMax = 600.f;
    ColorGradient velocityGradient;

    // Direction
    bool directionEnabled = false;
    float directionWeight = 0.5f;
    ColorGradient directionGradient;

    // Global hue rotation
    float hueRotateSpeed = 0.f;    // cycles / second (can be negative)
    float hueRotateAmount = 0.f;   // [0..1] fraction of hue wheel applied

    // Noise drift
    bool noiseEnabled = false;
    float noiseWeight = 0.5f;
    float noiseScale = 0.015f;
    float noiseSpeed = 0.1f;
    float noiseHueAmount = 0.5f;
    float noiseSatAmount = 0.f;
    float noiseBriAmount = 0.1f;

    // Collision flash
    bool collisionEnabled = false;
    float collisionWeight = 0.8f;
    float collisionIntensity = 1.f;
    float collisionDecay = 2.5f;   // energy units per second (decay toward 0)
    ColorGradient collisionGradient;
};

// ── Evaluator ─────────────────────────────────────────────────────────────────

class ParticleColorSystem {
public:
    void update(float dt);

    /// Returns linear-RGB float color for one particle.
    /// If tunables.enabled is false, returns white (caller falls back to tint).
    ofFloatColor evaluate(const Particle & p, const ParticleColorTunables & t) const;

private:
    float hueOffset_ = 0.f;   // accumulated hue shift [0..1) cycles
    float noiseTime_ = 0.f;
};
