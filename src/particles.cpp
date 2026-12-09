#include "particles.h"
#include "utils/graphicsmath.h"
#include <algorithm>
#include <cmath>

namespace pulse {

float Particle::alpha() const { return glm::clamp(1.f - age / lifetime, 0.f, 1.f); }
float Particle::size() const { return GraphicsMath::mix(endSize, startSize, alpha()); }
glm::vec4 Particle::color() const {
    const float a = alpha();
    const float opacity = style == ParticleStyle::Spray ? std::pow(a, 1.3f) * glm::smoothstep(0.f, .015f, age) * .9f : a;
    return glm::vec4(GraphicsMath::mix(endColor, startColor, a), opacity);
}

ParticleSystem::ParticleSystem(std::size_t capacity, std::uint32_t seed)
    : m_capacity(capacity), m_random(seed) {
    m_particles.reserve(capacity);
}

void ParticleSystem::setCapacity(std::size_t capacity) {
    m_capacity = capacity;
    if (m_particles.size() > capacity)
        m_particles.resize(capacity);
    m_particles.reserve(capacity);
}

void ParticleSystem::reset(std::uint32_t seed) {
    m_particles.clear();
    m_random.seed(seed);
    m_emissions.clear();
    m_dropped = 0;
}

float ParticleSystem::random() { return static_cast<float>(m_random() >> 8) * (1.f / 16777216.f); }

glm::vec3 ParticleSystem::direction() {
    const float y = 2 * random() - 1, phi = 6.28318530718f * random();
    const float r = std::sqrt(std::max(0.f, 1 - y * y));
    return {r * std::cos(phi), y, r * std::sin(phi)};
}

void ParticleSystem::spawn(const Particle &particle) {
    if (m_particles.size() < m_capacity)
        m_particles.push_back(particle);
    else
        ++m_dropped;
}

void ParticleSystem::update(float dt) {
    if (!std::isfinite(dt) || dt <= 0)
        return;
    for (std::size_t i = 0; i < m_particles.size();) {
        auto &p = m_particles[i];
        p.age += dt;
        if (p.age + 1e-6f >= p.lifetime) {
            p = m_particles.back();
            m_particles.pop_back();
            continue;
        }
        p.velocity = (p.velocity + p.acceleration * dt) * std::exp(-p.drag * dt);
        p.position += p.velocity * dt;
        ++i;
    }
}

void ParticleSystem::trail(float dt, const glm::vec3 &from, const glm::vec3 &to,
                           const EmitterSettings &settings, std::uint32_t emitterId) {
    if (!std::isfinite(dt) || dt <= 0 || !std::isfinite(settings.rate) || settings.rate <= 0)
        return;
    double &emission = m_emissions[emitterId];
    emission += static_cast<double>(settings.rate) * dt;
    const std::size_t count = static_cast<std::size_t>(std::floor(emission + 1e-7));
    emission = std::max(0.0, emission - count);
    const std::size_t attempt = std::min(count, m_capacity);
    m_dropped += count - attempt;
    for (std::size_t i = 0; i < attempt; ++i) {
        Particle p;
        p.position =
            GraphicsMath::mix(from, to, (i + .5f) / std::max<std::size_t>(count, 1)) + direction() * .025f;
        p.velocity = settings.velocity + direction() * (.1f + settings.speed * .25f * random());
        p.style = settings.style;
        if (p.style == ParticleStyle::Spray) {
            const auto motion = to - from;
            const auto forward = glm::dot(motion, motion) > 1e-10f ? glm::normalize(motion) : glm::vec3(0, 0, -1);
            const auto cross = glm::cross(forward, glm::vec3(0, 1, 0));
            const auto side = glm::dot(cross, cross) > 1e-6f ? glm::normalize(cross) : glm::vec3(1, 0, 0);
            const float scatter = .25f + settings.speed * .16f;
            p.position += side * ((random() - .5f) * .14f);
            p.velocity = settings.velocity - forward * (.45f + settings.speed * .10f * random()) +
                         side * ((random() * 2.f - 1.f) * scatter) +
                         glm::vec3(0, .5f + scatter * .65f * random(), 0);
        }
        p.acceleration = settings.gravity;
        p.drag = std::max(0.f, settings.drag);
        p.lifetime = std::max(.01f, settings.lifetime) * (.8f + .4f * random());
        p.startSize = std::max(.001f, settings.size) * (.7f + .6f * random());
        p.endSize = p.startSize * .08f;
        p.startColor = settings.color;
        p.endColor = settings.color * .25f;
        if (p.style == ParticleStyle::Spray) {
            p.startColor *= .8f + random() * .3f;
            p.endColor = p.startColor * glm::vec3(.28f, .12f, .42f);
        }
        spawn(p);
    }
}

void ParticleSystem::burst(const glm::vec3 &position, glm::vec3 normal, std::size_t count,
                           const EmitterSettings &settings) {
    normal = glm::dot(normal, normal) > 1e-8f ? glm::normalize(normal) : glm::vec3(0, 1, 0);
    const std::size_t attempt = std::min(count, m_capacity);
    m_dropped += count - attempt;
    for (std::size_t i = 0; i < attempt; ++i) {
        Particle p;
        glm::vec3 d = direction();
        if (glm::dot(d, normal) < 0)
            d = -d;
        p.position = position + normal * .025f;
        p.velocity =
            d * (settings.speed * (.3f + .7f * random())) + normal * (settings.speed * .2f);
        p.acceleration = settings.gravity;
        p.drag = std::max(0.f, settings.drag);
        p.lifetime = std::max(.01f, settings.lifetime) * (.65f + .7f * random());
        p.startSize = std::max(.001f, settings.size) * (.6f + .8f * random());
        p.endSize = p.startSize * .1f;
        p.startColor = settings.color;
        p.endColor = settings.burstEndColor;
        spawn(p);
    }
}

} // namespace pulse
