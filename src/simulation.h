#pragma once

#include "course.h"
#include "particles.h"
#include "physics.h"
#include "shatter.h"
#include <optional>
#include <string>

namespace pulse {

enum class Scenario {
    Runner,
    FreeFall,
    ForceMass,
    Gap,
    SpikeImpact,
    MovingSpike,
    ShardLanding,
    TrailLab,
    ParticleBurst,
    ParticleLab,
    Count
};
enum class RunState { Ready, Playing, Failed, Complete };

struct GlassTile {
    std::size_t boxIndex;
    bool steppedOn = false;
    std::optional<float> fallTime;
};

struct Parameters {
    float mass = 1, gravity = 9.81f, restitution = .65f, force = 8;
    float emissionRate = 180, lifetime = .9f, particleSpeed = 12;
    std::uint32_t seed = 7;
    std::size_t particleLimit = 6000;
    bool trailEnabled = true;
};

class Simulation {
  public:
    PhysicsWorld world;
    Course course = defaultCourse();
    ParticleSystem particles;
    ShatterSystem shatter;
    Parameters parameters;
    Scenario scenario = Scenario::Runner;
    RunState state = RunState::Ready;
    float steering = 0;
    std::size_t impactCount = 0;
    std::size_t manualBurstCount = 0;
    double visualTime = 0;
    void reset(Scenario chosen);
    void tick(float dt);
    void triggerBurst();
    void start();
    float progress() const;
    glm::vec3 focus() const;
    bool runnerScene() const;
    bool runnerStyle() const;
    const std::vector<GlassTile> &glassTiles() const { return m_glassTiles; }
    static const char *name(Scenario scenario);
    static const char *description(Scenario scenario);

  private:
    Box &box(glm::vec3 center, glm::vec3 halfSize, bool lethal = false);
    Body &body(glm::vec3 position, glm::vec3 velocity = glm::vec3(0));
    EmitterSettings emitter(bool spark = false) const;
    EmitterSettings impactEmitter() const;
    void updateGlass(float dt, bool checkBall);
    std::vector<GlassTile> m_glassTiles;
    double m_lastImpact = -1;
};

} // namespace pulse
