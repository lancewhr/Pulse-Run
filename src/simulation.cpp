#include "simulation.h"
#include "course.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/color_space.hpp>

namespace pulse {

const char *Simulation::name(Scenario s) {
    switch (s) {
    case Scenario::Runner:
        return "Play / Pulse Run";
    case Scenario::FreeFall:
        return "02  Gravity / free fall";
    case Scenario::ForceMass:
        return "03  Force and mass / F = ma";
    case Scenario::Gap:
        return "Showcase / cliff fall";
    case Scenario::SpikeImpact:
        return "Showcase / shatter and debris";
    case Scenario::MovingSpike:
        return "06  Moving spikes / ball shatter";
    case Scenario::ShardLanding:
        return "07  Debris / bounce and settle";
    case Scenario::TrailLab:
        return "Showcase / particle trail";
    case Scenario::ParticleBurst:
        return "09  Impact particles / fade and expire";
    case Scenario::ParticleLab:
        return "10  Particle laboratory / two emitters";
    case Scenario::Count: break;
    }
    return "";
}

const char *Simulation::description(Scenario s) {
    switch (s) {
    case Scenario::Runner:
        return "Steer with A / D or arrow keys. Avoid cyan/pink spikes and missing tiles. SPACE "
               "starts; R resets. Watch the sweeping blocks.";
    case Scenario::FreeFall:
        return "Two masses start at equal height with zero velocity. They fall together: gravity "
               "is independent of mass. Reset to repeat.";
    case Scenario::ForceMass:
        return "Equal forces push masses m (cyan) and 2m (gold). Cyan accelerates twice as "
               "quickly. Gravity and friction are disabled.";
    case Scenario::Gap:
        return "The ball approaches a 12 m cliff at the game's fixed speed. It loses support and falls, "
               "without shattering. R repeats; SPACE pauses.";
    case Scenario::SpikeImpact:
        return "At game speed, the ball hits cyan spikes and breaks once into purple shards plus pink-purple "
               "sparks. Leave controls untouched to collide; R repeats.";
    case Scenario::MovingSpike:
        return "Pink spikes sweep across three lanes. Leave controls untouched for a timed collision, "
               "or steer with A/D. The same shatter and debris physics apply.";
    case Scenario::ShardLanding:
        return "32 solid pieces scatter, bounce, tumble and settle on a finite platform. Pieces beyond "
               "its edges fall. Resting debris stays until R; SPACE pauses.";
    case Scenario::TrailLab:
        return "Inspect the moving pink-purple trail. Press B for an outward particle burst while moving. "
               "A/D steers; disable Particle trail to inspect bursts alone. R repeats.";
    case Scenario::ParticleBurst:
        return "An isolated burst uses the game's exact collision-particle settings. Watch its pink-purple "
               "color, shrinking size and expiration. B repeats; no continuous emission.";
    case Scenario::ParticleLab:
        return "Two independent pink-purple emitters. Test rate, lifetime, speed, seed and capacity. "
               "A small particle limit reveals dropped particles; disable emitters to watch expiration.";
    case Scenario::Count: break;
    }
    return "";
}

bool Simulation::runnerScene() const {
    return scenario == Scenario::Runner || scenario == Scenario::Gap || scenario == Scenario::SpikeImpact ||
           scenario == Scenario::MovingSpike || scenario == Scenario::TrailLab;
}

bool Simulation::runnerStyle() const {
    return scenario != Scenario::FreeFall && scenario != Scenario::ForceMass;
}

Box &Simulation::box(glm::vec3 center, glm::vec3 halfSize, bool lethal) {
    Box b;
    b.center = b.baseCenter = center;
    b.halfSize = halfSize;
    b.lethal = lethal;
    if (lethal)
        b.color = {.95f, .15f, .23f};
    world.boxes.push_back(b);
    return world.boxes.back();
}

Body &Simulation::body(glm::vec3 position, glm::vec3 velocity) {
    Body b;
    b.position = b.previousPosition = position;
    b.velocity = velocity;
    b.mass = parameters.mass;
    b.restitution = parameters.restitution;
    world.bodies.push_back(b);
    return world.bodies.back();
}

EmitterSettings Simulation::emitter(bool spark) const {
    EmitterSettings e;
    e.rate = parameters.emissionRate;
    e.lifetime = parameters.lifetime;
    e.speed = parameters.particleSpeed;
    if (spark) {
        e.color = {1, .62f, .15f};
        e.gravity = {0, -(runnerStyle() ? 9.81f : parameters.gravity) * .5f, 0};
        e.drag = .4f;
        e.size = .10f;
    }
    if (runnerStyle()) {
        static const glm::vec3 trailColor = glm::convertSRGBToLinear(glm::vec3(0xe4, 0x65, 0xff) / 255.f) * 1.6f;
        static const glm::vec3 impactColor = glm::convertSRGBToLinear(glm::vec3(0xf0, 0x75, 0xff) / 255.f) * 2.f;
        e.color = spark ? impactColor : trailColor;
        e.burstEndColor = e.color * .25f;
        e.rate *= .75f;
        e.size = spark ? .15f : .13f;
        if (spark) e.lifetime *= 1.2f;
    }
    if (runnerScene() && !spark) {
        e.style = ParticleStyle::Spray;
        e.size = .095f;
        e.lifetime *= .8f;
        e.gravity = {0, -1.6f, 0};
        e.drag = 1.15f;
    }
    return e;
}

EmitterSettings Simulation::impactEmitter() const {
    auto e = emitter(true);
    if (runnerStyle()) {
        e.size *= .65f;
        e.speed *= .55f;
        e.lifetime *= .7f;
    }
    return e;
}

void Simulation::reset(Scenario chosen) {
    scenario = chosen;
    world.clear();
    particles.reset(parameters.seed);
    shatter.reset();
    particles.setCapacity(parameters.particleLimit);
    visualTime = 0;
    impactCount = 0;
    manualBurstCount = 0;
    m_lastImpact = -1;
    steering = 0;
    state = chosen == Scenario::Runner ? RunState::Ready : RunState::Playing;
    world.gravity = {0, -(runnerStyle() ? 9.81f : parameters.gravity), 0};
    if (chosen == Scenario::Runner) {
        world.gravity = {0, -9.81f, 0};
        constexpr float tileHalfWidth = .98f;
        const glm::vec3 obstacleHalfSize(.735f);
        for (int row = 0; row < courseRows; ++row) {
            for (int lane = -1; lane <= 1; ++lane) {
                if (missingTile(row, lane)) continue;
                auto &tile = box({lane * 2.f, -.3f, 2.f - row * 4}, {tileHalfWidth, .3f, 1.98f});
                const float stage = row / 82.f;
                tile.color = glm::vec3(.10f + .08f * stage, .18f, .28f + .08f * stage);
            }
        }
        for (const auto &event : courseEvents) {
            if (event.kind == Hazard::Blocks) {
                for (int lane = -1; lane <= 1; ++lane) {
                    if (lane == event.safeLane) continue;
                    box({lane * 2.f, obstacleHalfSize.y, rowZ(event.row)}, obstacleHalfSize, true);
                }
            } else if (event.kind == Hazard::BlockSweep || event.kind == Hazard::GapBlock) {
                box({event.fixedLane * 2.f, obstacleHalfSize.y, rowZ(event.row)}, obstacleHalfSize, true);
            }
            if (hasMover(event.kind)) {
                const bool fullWidth = event.kind == Hazard::Sweep;
                auto &obstacle = box({moverCenterX(event), obstacleHalfSize.y, rowZ(event.row)},
                                     obstacleHalfSize, true);
                obstacle.amplitude = {fullWidth ? sweepAmplitude : event.localAmplitude, 0, 0};
                obstacle.angularSpeed = event.angularSpeed;
                obstacle.phase = sweepPhase(event);
                obstacle.center += obstacle.amplitude * std::sin(obstacle.phase);
                obstacle.color = {1.f, .48f, .12f};
            }
        }
        auto &player = body({0, .4501f, 2});
        player.mass = 1;
        player.restitution = 0;
        player.friction = 0;
    } else if (chosen == Scenario::FreeFall) {
        body({-1.2f, 6, 0});
        auto &second = body({1.2f, 6, 0});
        second.mass = parameters.mass * 2;
        second.color = {1, .65f, .15f};
    } else if (chosen == Scenario::ForceMass) {
        world.gravity = glm::vec3(0);
        body({-1.3f, .5f, 2}).friction = 0;
        auto &second = body({1.3f, .5f, 2});
        second.mass = parameters.mass * 2;
        second.color = {1, .65f, .15f};
        second.friction = 0;
        box({0, -.3f, -5}, {4, .3f, 15});
    } else if (chosen == Scenario::Gap) {
        box({0, -.3f, 4}, {3, .3f, 10});
        box({0, -.3f, -26}, {3, .3f, 8});
        body({0, .4501f, 12}, {0, 0, -runnerSpeed});
    } else if (chosen == Scenario::SpikeImpact || chosen == Scenario::MovingSpike || chosen == Scenario::TrailLab) {
        box({0, -.3f, -13}, {3, .3f, 25});
        if (chosen != Scenario::TrailLab) {
            auto &spike = box({0, .735f, -6}, glm::vec3(.735f), true);
            if (chosen == Scenario::MovingSpike) {
                spike.amplitude.x = 2;
                spike.angularSpeed = 1.8f;
                spike.phase = -spike.angularSpeed * ((8.f + 6.f - .735f - .45f) / runnerSpeed);
                spike.center.x = spike.amplitude.x * std::sin(spike.phase);
            }
        }
        body({0, .4501f, 8}, {0, 0, -runnerSpeed});
    } else if (chosen == Scenario::ShardLanding) {
        box({0, -.3f, 0}, {2.7f, .3f, 3});
        body({0, 1.4f, 0}).enabled = false;
        shatter.breakSphere(world.bodies[0].position, world.bodies[0].radius, {0, 0, 1}, parameters.seed);
    } else if (chosen == Scenario::ParticleBurst) {
        box({0, -.3f, 0}, {3, .3f, 3});
        body({0, 1, 0}).enabled = false;
        triggerBurst();
    } else {
        world.gravity = glm::vec3(0);
        box({0, -.4f, 0}, {5, .3f, 5});
        body({-1.6f, 1.5f, 0}).enabled = false;
        auto &b = body({1.6f, 1.5f, 0});
        b.enabled = false;
        b.color = {1, .45f, .7f};
    }
    if (runnerScene()) {
        auto &player = world.bodies[0];
        player.mass = 1;
        player.restitution = player.friction = 0;
    }
}

void Simulation::start() {
    if (state == RunState::Ready) {
        state = RunState::Playing;
        if (scenario == Scenario::Runner)
            world.bodies[0].velocity.z = -runnerSpeed;
    }
}

void Simulation::tick(float dt) {
    if (state == RunState::Ready) {
        particles.update(dt);
        return;
    }
    if (runnerScene() && (state == RunState::Failed || state == RunState::Complete)) {
        particles.update(dt);
        shatter.update(dt, world.boxes);
        return;
    }
    visualTime += dt;
    if (runnerScene() && state == RunState::Playing) {
        auto &b = world.bodies[0];
        b.force.x = steering * steeringAcceleration - b.velocity.x * steeringDamping;
        b.velocity.z = -runnerSpeed;
    }
    if (scenario == Scenario::ForceMass)
        for (auto &b : world.bodies)
            b.force = {0, 0, -parameters.force};
    world.step(dt);
    if (runnerScene()) {
        // Enforce the runner's forward drive after small impulses at tile seams.
        world.bodies[0].velocity.z = -runnerSpeed;
    }
    particles.update(dt);
    shatter.update(dt, world.boxes);
    if (parameters.trailEnabled && scenario != Scenario::ParticleBurst && scenario != Scenario::ShardLanding) {
        auto e = emitter();
        for (std::size_t i = 0; i < world.bodies.size(); ++i) {
            const auto &b = world.bodies[i];
            if (runnerScene() && state != RunState::Playing)
                continue;
            if (!runnerStyle()) e.color = b.color;
            const glm::vec3 offset =
                e.style == ParticleStyle::Spray ? glm::vec3(0, -b.radius * .3f, b.radius * .92f) :
                scenario == Scenario::ParticleLab ? glm::vec3(0, b.radius + .08f, 0) : glm::vec3(0);
            e.velocity = scenario == Scenario::ParticleLab ? glm::vec3(0, 1.8f, 0) : glm::vec3(0);
            particles.trail(dt, b.previousPosition + offset, b.position + offset, e,
                            static_cast<std::uint32_t>(i));
        }
    }
    for (const auto &contact : world.contacts) {
        const bool runnerHitHazard = runnerScene() && state == RunState::Playing && contact.lethal;
        if (runnerHitHazard || (contact.impactSpeed > 1.2f && visualTime - m_lastImpact > .07)) {
            const auto e = runnerHitHazard ? impactEmitter() : emitter(true);
            const glm::vec3 position = runnerHitHazard
                ? contact.position + contact.normal * .3f + glm::vec3(0, .45f, 0) : contact.position;
            const glm::vec3 normal = runnerHitHazard
                ? glm::normalize(contact.normal + glm::vec3(0, .55f, 0)) : contact.normal;
            particles.burst(position, normal, runnerHitHazard ? 48 : 90, e);
            ++impactCount;
            m_lastImpact = visualTime;
        }
        if (runnerHitHazard && state == RunState::Playing) {
            const auto &player = world.bodies[0];
            shatter.breakSphere(player.position, player.radius, contact.normal, parameters.seed);
            state = RunState::Failed;
            world.bodies[0].velocity.z *= .25f;
        }
    }
    if (runnerScene() && state == RunState::Playing) {
        if (world.bodies[0].position.y < -3)
            state = RunState::Failed;
        else if (world.bodies[0].position.z < (scenario == Scenario::Runner ? finishZ : -34.f))
            state = RunState::Complete;
    }
    if (runnerScene() &&
        (state == RunState::Failed || state == RunState::Complete)) {
        world.bodies[0].velocity.x *= std::exp(-5 * dt);
        world.bodies[0].velocity.z *= std::exp(-5 * dt);
    }
}

void Simulation::triggerBurst() {
    if (state == RunState::Failed || state == RunState::Complete || shatter.shattered())
        return;
    const glm::vec3 point =
        world.bodies.empty() ? glm::vec3(0, 1, 0)
                             : world.bodies[0].position + glm::vec3(0, world.bodies[0].radius, 0);
    const auto before = particles.particles().size();
    particles.burst(point, {0, 1, 0}, runnerStyle() ? 48 : 220, impactEmitter());
    if (particles.particles().size() > before) ++manualBurstCount;
}

float Simulation::progress() const {
    if (scenario != Scenario::Runner || world.bodies.empty())
        return 0;
    return glm::clamp((2 - world.bodies[0].position.z) / (2.f - finishZ), 0.f, 1.f);
}

glm::vec3 Simulation::focus() const {
    if (runnerScene())
        return {0, 0, world.bodies[0].position.z - 5};
    if (scenario == Scenario::ForceMass)
        return {0, .5f, std::max(-15.f, world.bodies[0].position.z)};
    if (scenario == Scenario::Gap)
        return {0, 0, -3};
    if (scenario == Scenario::FreeFall)
        return {0, 2, 0};
    return {0, 1.3f, 0};
}

} // namespace pulse
