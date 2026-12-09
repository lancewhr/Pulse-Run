#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <random>
#include <unordered_map>
#include <vector>

namespace pulse {

enum class ParticleStyle { Glow, Spray };

struct Particle {
    glm::vec3 position{0}, velocity{0}, startColor{1}, endColor{1};
    glm::vec3 acceleration{0};
    float age = 0, lifetime = 1, startSize = .1f, endSize = .01f, drag = 0;
    ParticleStyle style = ParticleStyle::Glow;
    float alpha() const;
    float size() const;
    glm::vec4 color() const;
};

struct EmitterSettings {
    float rate = 180, lifetime = .9f, size = .12f, speed = 2, drag = 1;
    glm::vec3 gravity{0, -.8f, 0};
    glm::vec3 velocity{0};
    glm::vec3 color{.08f, .85f, 1};
    glm::vec3 burstEndColor{.9f, .12f, .025f};
    ParticleStyle style = ParticleStyle::Glow;
};

class ParticleSystem {
  public:
    explicit ParticleSystem(std::size_t capacity = 6000, std::uint32_t seed = 7);
    void reset(std::uint32_t seed);
    void update(float dt);
    void trail(float dt, const glm::vec3 &from, const glm::vec3 &to,
               const EmitterSettings &settings, std::uint32_t emitterId = 0);
    void burst(const glm::vec3 &position, glm::vec3 normal, std::size_t count,
               const EmitterSettings &settings);
    const std::vector<Particle> &particles() const { return m_particles; }
    std::size_t capacity() const { return m_capacity; }
    std::size_t dropped() const { return m_dropped; }
    void setCapacity(std::size_t capacity);

  private:
    float random();
    glm::vec3 direction();
    void spawn(const Particle &particle);
    std::vector<Particle> m_particles;
    std::size_t m_capacity, m_dropped = 0;
    std::mt19937 m_random;
    std::unordered_map<std::uint32_t, double> m_emissions;
};

} // namespace pulse
