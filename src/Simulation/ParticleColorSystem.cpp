#include "ParticleColorSystem.h"
#include "Particle.h"
#include "ofMath.h"
#include <algorithm>
#include <cmath>

// ── ColorGradient ─────────────────────────────────────────────────────────────

ofFloatColor ColorGradient::sample(float t) const {
    if(stops.empty()) {
        return ofFloatColor(1.f, 1.f, 1.f, 1.f);
    }
    if(stops.size() == 1) {
        return stops[0].color;
    }
    t = glm::clamp(t, 0.f, 1.f);
    // Find bracketing pair (stops need not be sorted, but should be)
    const ColorStop * lo = &stops.front();
    const ColorStop * hi = &stops.back();
    for(std::size_t i = 0; i + 1 < stops.size(); ++i) {
        if(t >= stops[i].t && t <= stops[i + 1].t) {
            lo = &stops[i];
            hi = &stops[i + 1];
            break;
        }
    }
    const float span = hi->t - lo->t;
    if(span < 1e-6f) {
        return lo->color;
    }
    const float u = glm::clamp((t - lo->t) / span, 0.f, 1.f);
    ofFloatColor out;
    out.r = lo->color.r + u * (hi->color.r - lo->color.r);
    out.g = lo->color.g + u * (hi->color.g - lo->color.g);
    out.b = lo->color.b + u * (hi->color.b - lo->color.b);
    out.a = lo->color.a + u * (hi->color.a - lo->color.a);
    return out;
}

ColorGradient ColorGradient::fromJson(const ofJson & j) {
    ColorGradient g;
    if(!j.is_array()) {
        return g;
    }
    for(const auto & entry : j) {
        if(!entry.is_object()) {
            continue;
        }
        ColorStop s;
        s.t = entry.value("t", 0.f);
        s.color.r = entry.value("r", 1.f);
        s.color.g = entry.value("g", 1.f);
        s.color.b = entry.value("b", 1.f);
        s.color.a = entry.value("a", 1.f);
        g.stops.push_back(s);
    }
    // Ensure sorted by t ascending
    std::sort(g.stops.begin(), g.stops.end(), [](const ColorStop & a, const ColorStop & b) {
        return a.t < b.t;
    });
    return g;
}

ofJson ColorGradient::toJson() const {
    ofJson arr = ofJson::array();
    for(const auto & s : stops) {
        arr.push_back({{"t", s.t}, {"r", s.color.r}, {"g", s.color.g}, {"b", s.color.b}, {"a", s.color.a}});
    }
    return arr;
}

// ── ParticleColorSystem ───────────────────────────────────────────────────────

void ParticleColorSystem::update(float dt) {
    hueOffset_ += dt; // in seconds; used with hueRotateSpeed below
    noiseTime_ += dt;
}

ofFloatColor ParticleColorSystem::evaluate(const Particle & p, const ParticleColorTunables & t) const {
    if(!t.enabled) {
        return ofFloatColor(1.f, 1.f, 1.f, 1.f);
    }

    // Weighted accumulator
    float accR = 0.f, accG = 0.f, accB = 0.f;
    float totalW = 0.f;

    auto addContrib = [&](const ofFloatColor & c, float w) {
        if(w <= 0.f) {
            return;
        }
        accR += c.r * w;
        accG += c.g * w;
        accB += c.b * w;
        totalW += w;
    };

    // -- Spawn influence
    if(t.spawnEnabled && t.spawnWeight > 0.f && !t.spawnGradient.empty()) {
        const float tSample = glm::clamp(p.colorSeed, 0.f, 1.f);
        addContrib(t.spawnGradient.sample(tSample), t.spawnWeight);
    }

    // -- Lifetime influence
    if(t.lifetimeEnabled && t.lifetimeWeight > 0.f && !t.lifetimeGradient.empty()) {
        const float ageFrac = p.maxLife > 0.f ? p.life / p.maxLife : 0.f;
        addContrib(t.lifetimeGradient.sample(ageFrac), t.lifetimeWeight);
    }

    // -- Velocity influence
    if(t.velocityEnabled && t.velocityWeight > 0.f && !t.velocityGradient.empty()) {
        const float speed = glm::length(p.velocity);
        const float range = std::max(t.speedMax - t.speedMin, 1.f);
        const float tSpd = glm::clamp((speed - t.speedMin) / range, 0.f, 1.f);
        addContrib(t.velocityGradient.sample(tSpd), t.velocityWeight);
    }

    // -- Direction influence (0 = upward, 1 = downward component dominant)
    if(t.directionEnabled && t.directionWeight > 0.f && !t.directionGradient.empty()) {
        const float speed = glm::length(p.velocity);
        const float vyNorm = speed > 1e-4f ? (p.velocity.y / speed) * 0.5f + 0.5f : 0.5f;
        addContrib(t.directionGradient.sample(glm::clamp(vyNorm, 0.f, 1.f)), t.directionWeight);
    }

    // -- Collision flash
    if(t.collisionEnabled && t.collisionWeight > 0.f && p.collisionEnergy > 0.f && !t.collisionGradient.empty()) {
        const float ce = glm::clamp(p.collisionEnergy, 0.f, 1.f);
        const float w = t.collisionWeight * ce;
        addContrib(t.collisionGradient.sample(ce), w);
    }

    // If nothing contributed, fallback to white so existing tint behavior kicks in
    ofFloatColor result;
    if(totalW > 1e-6f) {
        result.r = accR / totalW;
        result.g = accG / totalW;
        result.b = accB / totalW;
    } else {
        result.r = result.g = result.b = 1.f;
    }
    result.a = 1.f;

    // -- Noise modulation (applied in HSB space)
    if(t.noiseEnabled && (t.noiseHueAmount > 0.f || t.noiseSatAmount > 0.f || t.noiseBriAmount > 0.f)) {
        const float nx = ofNoise(p.position.x * t.noiseScale, p.position.y * t.noiseScale, noiseTime_ * t.noiseSpeed);
        // nx is in [0,1]; center around 0.5 for bidirectional shifts
        const float nShift = (nx - 0.5f) * 2.f; // [-1, 1]

        float h = result.getHue();
        float s = result.getSaturation();
        float b = result.getBrightness();

        h = std::fmod(h + nShift * t.noiseHueAmount * 180.f + 360.f, 360.f);
        s = glm::clamp(s + nShift * t.noiseSatAmount, 0.f, 1.f);
        b = glm::clamp(b + nShift * t.noiseBriAmount, 0.f, 1.f);

        result.setHsb(h, s, b);
        result.a = 1.f;
    }

    // -- Global hue rotation
    if(t.hueRotateAmount > 0.f && t.hueRotateSpeed != 0.f) {
        const float degreesShift = std::fmod(hueOffset_ * t.hueRotateSpeed * t.hueRotateAmount * 360.f, 360.f);
        float h = std::fmod(result.getHue() + degreesShift + 360.f, 360.f);
        result.setHsb(h, result.getSaturation(), result.getBrightness());
        result.a = 1.f;
    }

    result.r = glm::clamp(result.r, 0.f, 1.f);
    result.g = glm::clamp(result.g, 0.f, 1.f);
    result.b = glm::clamp(result.b, 0.f, 1.f);
    return result;
}
