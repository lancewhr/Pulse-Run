#include "simulation.h"
#include "course.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/color_space.hpp>

namespace pulse {

const char *Simulation::name(Scenario s) {
    switch (s) {
    case Scenario::Runner:
        return "01  Pulse Run / playable course";
    case Scenario::FreeFall:
        return "02  Gravity / free fall";
    case Scenario::ForceMass:
        return "03  Force and mass / F = ma";
    case Scenario::Bounce:
        return "04  Platform contact / restitution";
    case Scenario::MovingObstacle:
        return "05  Moving obstacle / relative velocity";
    case Scenario::Gap:
        return "06  Platform edge / falling through a gap";
    case Scenario::FastCollision:
        return "07  Fast sphere / thin-wall collision";
    case Scenario::SphereCollision:
        return "08  Two spheres / momentum transfer";
    case Scenario::ParticleLab:
        return "09  Particle laboratory / emitters";
    }
    return "";
}

const char *Simulation::description(Scenario s) {
    switch (s) {
    case Scenario::Runner:
        return "Steer with A / D or arrow keys. Avoid coral blocks and missing tiles. SPACE "
               "starts; R resets. Watch the sweeping blocks.";
    case Scenario::FreeFall:
        return "Two masses start at equal height with zero velocity. They fall together: gravity "
               "is independent of mass. Reset to repeat.";
    case Scenario::ForceMass:
        return "Equal forces push masses m (cyan) and 2m (gold). Cyan accelerates twice as "
               "quickly. Gravity and friction are disabled.";
    case Scenario::Bounce:
        return "A sphere drops onto a platform. Adjust restitution and reset: zero settles; one "
               "retains impact speed. Low-speed contacts settle.";
    case Scenario::MovingObstacle:
        return "A translating coral block strikes a sphere. Contact response uses velocity "
               "relative to the moving collider; sparks mark the impact.";
    case Scenario::Gap:
        return "A sphere advances across a platform, loses support, and falls into the gap. Its "
               "height is simulated, not pinned to the track.";
    case Scenario::FastCollision:
        return "A sphere travels at 120 m/s toward a 0.10 m wall. Adaptive substeps detect the "
               "wall; restitution controls its rebound.";
    case Scenario::SphereCollision:
        return "A moving sphere hits a second sphere of twice the mass. Linear collision impulses "
               "transfer momentum according to both masses.";
    case Scenario::ParticleLab:
        return "Two independent continuous emitters. Change rate, lifetime, speed, seed or "
               "population limit. B adds a burst; disable trails to watch expiration.";
    }
    return "";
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
        e.gravity = {0, -(scenario == Scenario::Runner ? 9.81f : parameters.gravity) * .5f, 0};
        e.drag = .4f;
        e.size = .10f;
    }
    return e;
}

void Simulation::reset(Scenario chosen) {
    scenario = chosen;
    world.clear();
    particles.reset(parameters.seed);
    particles.setCapacity(parameters.particleLimit);
    visualTime = 0;
    impactCount = 0;
    m_lastImpact = -1;
    steering = 0;
    state = chosen == Scenario::Runner ? RunState::Ready : RunState::Playing;
    world.gravity = {0, -parameters.gravity, 0};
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
    } else if (chosen == Scenario::Bounce) {
        box({0, -.3f, 0}, {5, .3f, 5});
        body({0, 5, 0});
    } else if (chosen == Scenario::MovingObstacle) {
        world.gravity = glm::vec3(0);
        auto &mover = box({-3, .5f, 0}, {.45f, .8f, 1}, true);
        mover.amplitude = {3, 0, 0};
        mover.angularSpeed = 1;
        body({0, .5f, 0}).friction = 0;
        box({0, -.4f, 0}, {7, .3f, 4});
    } else if (chosen == Scenario::Gap) {
        box({0, -.3f, 2}, {2, .3f, 4});
        box({0, -.3f, -10}, {2, .3f, 3});
        auto &b = body({0, .4501f, 4}, {0, 0, -runnerSpeed});
        b.friction = 0;
        b.restitution = 0;
    } else if (chosen == Scenario::FastCollision) {
        world.gravity = glm::vec3(0);
        box({0, .5f, 0}, {.05f, 2, 3}, true);
        auto &b = body({-5, .5f, 0}, {120, 0, 0});
        b.friction = 0;
        box({0, -.4f, 0}, {8, .3f, 5});
    } else if (chosen == Scenario::SphereCollision) {
        world.gravity = glm::vec3(0);
        auto &a = body({-3, .5f, 0}, {5, 0, 0});
        a.friction = 0;
        auto &b = body({0, .5f, 0});
        b.mass *= 2;
        b.color = {1, .65f, .15f};
        b.friction = 0;
        box({0, -.4f, 0}, {7, .3f, 4});
    } else {
        world.gravity = glm::vec3(0);
        box({0, -.4f, 0}, {5, .3f, 5});
        body({-1.6f, 1.5f, 0}).enabled = false;
        auto &b = body({1.6f, 1.5f, 0});
        b.enabled = false;
        b.color = {1, .45f, .7f};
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
    if (scenario == Scenario::Runner && (state == RunState::Failed || state == RunState::Complete)) {
        particles.update(dt);
        return;
    }
    visualTime += dt;
    if (scenario == Scenario::Runner && state == RunState::Playing) {
        auto &b = world.bodies[0];
        b.force.x = steering * steeringAcceleration - b.velocity.x * steeringDamping;
        b.velocity.z = -runnerSpeed;
    }
    if (scenario == Scenario::ForceMass)
        for (auto &b : world.bodies)
            b.force = {0, 0, -parameters.force};
    world.step(dt);
    if (scenario == Scenario::Runner) {
        // Enforce the runner's forward drive after small impulses at tile seams.
        world.bodies[0].velocity.z = -runnerSpeed;
    }
    particles.update(dt);
    if (parameters.trailEnabled) {
        static const glm::vec3 runnerTrailColor = glm::convertSRGBToLinear(glm::vec3(0x74, 0x55, 0x80) / 255.f);
        auto e = emitter();
        for (std::size_t i = 0; i < world.bodies.size(); ++i) {
            const auto &b = world.bodies[i];
            if (scenario == Scenario::Runner && state != RunState::Playing)
                continue;
            e.color = scenario == Scenario::Runner ? runnerTrailColor : b.color;
            const glm::vec3 offset =
                scenario == Scenario::ParticleLab ? glm::vec3(0, b.radius + .08f, 0) : glm::vec3(0);
            e.velocity = scenario == Scenario::ParticleLab ? glm::vec3(0, 1.8f, 0) : glm::vec3(0);
            particles.trail(dt, b.previousPosition + offset, b.position + offset, e,
                            static_cast<std::uint32_t>(i));
        }
    }
    for (const auto &contact : world.contacts) {
        const bool runnerHitHazard = scenario == Scenario::Runner && contact.lethal;
        if (contact.impactSpeed > 1.2f && visualTime - m_lastImpact > .07) {
            auto e = emitter(true);
            if (runnerHitHazard) {
                static const glm::vec3 crashColor = glm::convertSRGBToLinear(glm::vec3(0x5a, 0x41, 0x63) / 255.f);
                e.color = crashColor;
            }
            particles.burst(contact.position, contact.normal, 90, e);
            ++impactCount;
            m_lastImpact = visualTime;
        }
        if (runnerHitHazard && state == RunState::Playing) {
            state = RunState::Failed;
            world.bodies[0].velocity.z *= .25f;
        }
    }
    if (scenario == Scenario::Runner && state == RunState::Playing) {
        if (world.bodies[0].position.y < -3)
            state = RunState::Failed;
        else if (world.bodies[0].position.z < finishZ)
            state = RunState::Complete;
    }
    if (scenario == Scenario::Runner &&
        (state == RunState::Failed || state == RunState::Complete)) {
        world.bodies[0].velocity.x *= std::exp(-5 * dt);
        world.bodies[0].velocity.z *= std::exp(-5 * dt);
    }
}

void Simulation::triggerBurst() {
    const glm::vec3 point =
        world.bodies.empty() ? glm::vec3(0, 1, 0)
                             : world.bodies[0].position + glm::vec3(0, world.bodies[0].radius, 0);
    particles.burst(point, {0, 1, 0}, 220, emitter(true));
}

float Simulation::progress() const {
    if (scenario != Scenario::Runner || world.bodies.empty())
        return 0;
    return glm::clamp((2 - world.bodies[0].position.z) / (2.f - finishZ), 0.f, 1.f);
}

glm::vec3 Simulation::focus() const {
    if (scenario == Scenario::Runner)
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
