#include "particles.h"
#include "physics.h"
#include "simulation.h"
#include "course.h"
#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace pulse;

static int passed = 0, failed = 0;
static void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}
static void near(float actual, float expected, float tolerance, const char *message) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance)
        throw std::runtime_error(std::string(message) + ": actual=" + std::to_string(actual) +
                                 ", expected=" + std::to_string(expected));
}
static void test(const char *name, const std::function<void()> &f) {
    try {
        f();
        ++passed;
        std::cout << "PASS  " << name << '\n';
    } catch (const std::exception &e) {
        ++failed;
        std::cout << "FAIL  " << name << ": " << e.what() << '\n';
    }
}
static Box makeBox(glm::vec3 center, glm::vec3 halfSize) {
    Box b;
    b.center = b.baseCenter = center;
    b.halfSize = halfSize;
    return b;
}
static Body makeBody(glm::vec3 position, glm::vec3 velocity = glm::vec3(0)) {
    Body b;
    b.position = b.previousPosition = position;
    b.velocity = velocity;
    b.friction = 0;
    return b;
}

int main() {
    test("Free fall agrees with analytic velocity and converges in position", [] {
        auto run = [](float h, int steps) {
            PhysicsWorld w;
            w.bodies.push_back(makeBody({0, 10, 0}));
            for (int i = 0; i < steps; ++i)
                w.step(h);
            return w.bodies[0];
        };
        const auto coarse = run(1.f / 60, 60), fine = run(1.f / 240, 240);
        near(fine.velocity.y, -9.81f, .001f, "v = gt");
        near(fine.position.y, 10 - .5f * 9.81f, .03f, "y = y0 + 0.5gt^2");
        require(std::abs(fine.position.y - 5.095f) < std::abs(coarse.position.y - 5.095f),
                "smaller timesteps should reduce error");
    });
    test("Gravity is independent of body mass", [] {
        PhysicsWorld w;
        w.bodies = {makeBody({-2, 10, 0}), makeBody({2, 10, 0})};
        w.bodies[1].mass = 8;
        for (int i = 0; i < 120; ++i)
            w.step(1.f / 120);
        near(w.bodies[0].position.y, w.bodies[1].position.y, 1e-5f, "equal fall height");
    });
    test("Equal forces produce inverse-mass acceleration and forces clear", [] {
        PhysicsWorld w;
        w.gravity = glm::vec3(0);
        w.bodies = {makeBody({-2, 0, 0}), makeBody({2, 0, 0})};
        w.bodies[1].mass = 2;
        for (int i = 0; i < 120; ++i) {
            for (auto &b : w.bodies)
                b.force = {0, 0, -6};
            w.step(1.f / 120);
        }
        near(w.bodies[0].velocity.z, -6, .001f, "first mass");
        near(w.bodies[1].velocity.z, -3, .001f, "second mass");
        w.step(1.f / 120);
        near(w.bodies[0].velocity.z, -6, .001f, "force must not persist");
    });
    test("Stable supported contact over ten seconds", [] {
        PhysicsWorld w;
        w.boxes.push_back(makeBox({0, -.5f, 0}, {4, .5f, 4}));
        w.bodies.push_back(makeBody({0, 4, 0}));
        w.bodies[0].restitution = 0;
        for (int i = 0; i < 1200; ++i)
            w.step(1.f / 120);
        near(w.bodies[0].position.y, .45f, .002f, "resting height");
        near(w.bodies[0].velocity.y, 0, .001f, "resting vertical speed");
    });
    test("Restitution 0, 0.5 and 1 control bounce speed", [] {
        for (float e : {0.f, .5f, 1.f}) {
            PhysicsWorld w;
            w.gravity = glm::vec3(0);
            w.boxes.push_back(makeBox({0, -.5f, 0}, {4, .5f, 4}));
            w.bodies.push_back(makeBody({0, .46f, 0}, {0, -4, 0}));
            w.bodies[0].restitution = e;
            w.step(.01f);
            near(w.bodies[0].velocity.y, 4 * e, .001f, "normal rebound");
        }
    });
    test("Friction reduces tangential motion without reversing it", [] {
        PhysicsWorld w;
        w.gravity = glm::vec3(0);
        w.boxes.push_back(makeBox({0, -.5f, 0}, {4, .5f, 4}));
        w.bodies.push_back(makeBody({0, .46f, 0}, {2, -4, 0}));
        w.bodies[0].restitution = 0;
        w.bodies[0].friction = .25f;
        w.step(.01f);
        near(w.bodies[0].velocity.x, 1, .001f, "Coulomb friction");
    });
    test("Sphere-box corners use geometric distance", [] {
        Body b = makeBody({1.4f, 1.4f, 0});
        Box box = makeBox({0, 0, 0}, {1, 1, 1});
        glm::vec3 n;
        float depth;
        require(!PhysicsWorld::sphereBox(b, box, n, depth), "expanded AABB corner false positive");
        b.position = {1.2f, 1.2f, 0};
        require(PhysicsWorld::sphereBox(b, box, n, depth), "corner contact");
        near(n.x, .70710678f, .001f, "corner normal");
    });
    test("Sphere initially inside a box is expelled safely", [] {
        PhysicsWorld w;
        w.gravity = glm::vec3(0);
        w.boxes.push_back(makeBox({0, 0, 0}, {1, 1, 1}));
        w.bodies.push_back(makeBody({0, 0, 0}));
        w.step(1.f / 120);
        glm::vec3 n;
        float depth;
        require(!PhysicsWorld::sphereBox(w.bodies[0], w.boxes[0], n, depth),
                "inside body remains embedded");
    });
    test("Finite platform support is lost at its edge", [] {
        PhysicsWorld w;
        w.boxes.push_back(makeBox({0, -.5f, 0}, {1, .5f, 2}));
        w.bodies.push_back(makeBody({0, .4501f, 0}, {4, 0, 0}));
        w.bodies[0].restitution = 0;
        for (int i = 0; i < 120; ++i)
            w.step(1.f / 120);
        require(w.bodies[0].position.y < -1, "sphere did not fall off edge");
    });
    test("Moving collider transfers its relative velocity", [] {
        PhysicsWorld w;
        w.gravity = glm::vec3(0);
        auto box = makeBox({-.96f, 0, 0}, {.5f, 2, 2});
        box.amplitude = {1, 0, 0};
        box.angularSpeed = 2;
        w.boxes.push_back(box);
        w.bodies.push_back(makeBody({0, 0, 0}));
        w.bodies[0].restitution = .5f;
        w.step(.01f);
        near(w.bodies[0].velocity.x, 3, .02f, "moving-wall impulse");
        require(!w.contacts.empty(), "missing contact event");
    });
    test("High-speed spheres cannot tunnel through a thin wall", [] {
        for (float speed : {120.f, 300.f, 1000.f}) {
            PhysicsWorld w;
            w.gravity = glm::vec3(0);
            w.boxes.push_back(makeBox({0, 0, 0}, {.005f, 4, 4}));
            w.bodies.push_back(makeBody({-1, 0, 0}, {speed, 0, 0}));
            w.bodies[0].restitution = 1;
            w.step(1.f / 60);
            require(w.bodies[0].position.x < 0 && w.bodies[0].velocity.x < 0,
                    "thin-wall tunneling");
            require(w.lastSubsteps > 1, "substeps not selected");
        }
    });
    test("Elastic sphere collision conserves momentum and kinetic energy", [] {
        PhysicsWorld w;
        w.gravity = glm::vec3(0);
        w.bodies = {makeBody({-.46f, 0, 0}, {4, 0, 0}), makeBody({.46f, 0, 0})};
        w.bodies[1].mass = 2;
        for (auto &b : w.bodies)
            b.restitution = 1;
        w.step(.01f);
        near(w.bodies[0].velocity.x + 2 * w.bodies[1].velocity.x, 4, .001f, "momentum");
        near(.5f * glm::dot(w.bodies[0].velocity, w.bodies[0].velocity) +
                 glm::dot(w.bodies[1].velocity, w.bodies[1].velocity),
             8, .001f, "energy");
    });
    test("Fixed-step physics agrees at 30, 60 and 144 render FPS", [] {
        auto run = [](int fps) {
            PhysicsWorld w;
            w.bodies.push_back(makeBody({0, 100, 0}));
            FixedClock c;
            for (int i = 0; i < fps * 2; ++i)
                c.advance(1.0 / fps, [&](float h) { w.step(h); });
            return w.bodies[0];
        };
        const auto a = run(30), b = run(60), c = run(144);
        near(a.position.y, b.position.y, 1e-6f, "30/60 fps");
        near(a.position.y, c.position.y, 1e-6f, "30/144 fps");
    });
    test("Clock clamps stalls and ignores invalid elapsed values", [] {
        FixedClock c;
        int calls = 0;
        c.advance(50, [&](float) { ++calls; });
        require(calls == 30, "stall backlog not bounded");
        c.advance(-1, [&](float) { ++calls; });
        require(calls == 30, "negative time accepted");
        c.reset();
        near(static_cast<float>(c.alpha()), 0, 0, "clock reset");
    });
    test("Zero particle emission and zero capacity are safe", [] {
        ParticleSystem p(0);
        EmitterSettings e;
        e.rate = 0;
        p.trail(1, {0, 0, 0}, {0, 0, 0}, e);
        p.burst({0, 0, 0}, {0, 0, 0}, 10, e);
        require(p.particles().empty(), "particles at zero capacity");
        require(p.dropped() == 10, "drop count");
    });
    test("Fractional emissions accumulate independently for multiple emitters", [] {
        ParticleSystem p;
        EmitterSettings e;
        e.rate = 1;
        for (int i = 0; i < 120; ++i) {
            p.trail(1.f / 120, {-2, 0, 0}, {-2, 0, 0}, e, 0);
            p.trail(1.f / 120, {2, 0, 0}, {2, 0, 0}, e, 1);
        }
        require(p.particles().size() == 2, "independent emitter count");
        require(p.particles()[0].position.x < 0 && p.particles()[1].position.x > 0,
                "emitter positions");
    });
    test("Trail samples a moving segment rather than one endpoint", [] {
        ParticleSystem p;
        EmitterSettings e;
        e.rate = 100;
        p.trail(.1f, {-5, 0, 0}, {5, 0, 0}, e);
        require(p.particles().size() == 10, "spawn count");
        require(p.particles().front().position.x < -4 && p.particles().back().position.x > 4,
                "trail segment coverage");
    });
    test("Particle age fades color and size; all particles expire", [] {
        ParticleSystem p;
        EmitterSettings e;
        e.lifetime = 1;
        p.burst({0, 0, 0}, {0, 1, 0}, 50, e);
        const float alpha = p.particles()[0].alpha(), size = p.particles()[0].size();
        p.update(.2f);
        require(p.particles()[0].alpha() < alpha && p.particles()[0].size() < size,
                "lifetime animation");
        p.update(2);
        require(p.particles().empty(), "expired particles remain");
    });
    test("Random seeds repeat exactly and different seeds change particles", [] {
        ParticleSystem a(100, 7), b(100, 7), c(100, 8);
        EmitterSettings e;
        a.burst({0, 0, 0}, {0, 1, 0}, 50, e);
        b.burst({0, 0, 0}, {0, 1, 0}, 50, e);
        c.burst({0, 0, 0}, {0, 1, 0}, 50, e);
        for (std::size_t i = 0; i < 50; ++i)
            require(a.particles()[i].velocity == b.particles()[i].velocity, "same seed changed");
        require(a.particles()[0].velocity != c.particles()[0].velocity,
                "different seeds identical");
        a.reset(7);
        a.burst({0, 0, 0}, {0, 1, 0}, 50, e);
        require(a.particles()[0].velocity == b.particles()[0].velocity, "reset failed to reseed");
    });
    test("Capacity is bounded and expired storage is reused", [] {
        ParticleSystem p(32);
        EmitterSettings e;
        p.burst({0, 0, 0}, {0, 1, 0}, 100, e);
        require(p.particles().size() == 32 && p.dropped() == 68, "population limit");
        p.update(5);
        p.burst({0, 0, 0}, {0, 1, 0}, 20, e);
        require(p.particles().size() == 20, "storage reuse");
        p.setCapacity(8);
        require(p.particles().size() == 8, "capacity reduction");
    });
    test("Particle velocity responds to gravity and drag", [] {
        ParticleSystem p;
        EmitterSettings e;
        e.speed = 0;
        e.gravity = {0, -10, 0};
        e.drag = 0;
        p.burst({0, 0, 0}, {0, 1, 0}, 1, e);
        p.update(.1f);
        near(p.particles()[0].velocity.y, -1, .001f, "particle gravity");
        e.gravity = glm::vec3(0);
        e.speed = 4;
        e.drag = 2;
        p.reset(7);
        p.burst({0, 0, 0}, {0, 1, 0}, 1, e);
        float before = glm::length(p.particles()[0].velocity);
        p.update(.1f);
        require(glm::length(p.particles()[0].velocity) < before, "particle drag");
    });
    test("Every scenario resets world, events, particle count and clock", [] {
        Simulation s;
        for (int n = 0; n < static_cast<int>(Scenario::Count); ++n) {
            Simulation fresh;
            fresh.reset(static_cast<Scenario>(n));
            s.reset(static_cast<Scenario>(n));
            s.start();
            s.triggerBurst();
            for (int i = 0; i < 60; ++i)
                s.tick(1.f / 120);
            s.reset(static_cast<Scenario>(n));
            require(s.world.time == 0 && s.visualTime == 0 && s.impactCount == 0 &&
                        s.particles.particles().size() == fresh.particles.particles().size() &&
                        s.shatter.shards().size() == fresh.shatter.shards().size() &&
                        s.shatter.shattered() == fresh.shatter.shattered(),
                    "incomplete scenario reset");
        }
    });
    test("Runner can fail from a gap, then reset without stale state", [] {
        Simulation s;
        s.reset(Scenario::Runner);
        require(s.state == RunState::Ready, "start state");
        s.start();
        for (int i = 0; i < 1300 && s.state == RunState::Playing; ++i)
            s.tick(1.f / 120);
        require(s.state == RunState::Failed, "gap did not fail the run");
        s.reset(Scenario::Runner);
        near(s.world.bodies[0].position.z, 2, 0, "spawn position");
        require(s.state == RunState::Ready, "reset state");
    });
    test("Sphere shards reconstruct a closed sphere and animate reproducibly", [] {
        ShatterSystem system;
        const glm::vec3 center(2, .45f, -4);
        constexpr float radius = .45f;
        system.breakSphere(center, radius, {0, 0, 1}, 7);
        require(system.shattered() && !system.shards().empty(), "sphere did not break");
        float volume = 0;
        for (const auto &shard : system.shards()) {
            require(!shard.shell.empty() && !shard.interior.empty(), "shard has no solid geometry");
            for (const auto &vertex : shard.shell) {
                const auto radial = shard.position + vertex.position - center;
                near(glm::length(radial), radius, 1e-5f, "shell no longer matches the original sphere");
                near(glm::dot(glm::normalize(radial), vertex.normal), 1.f, 1e-5f,
                     "outer sphere normal is incorrect");
            }
            for (const auto *surface : {&shard.shell, &shard.interior}) {
                require(surface->size() % 3 == 0, "incomplete shard triangle");
                for (std::size_t i = 0; i < surface->size(); i += 3) {
                    const auto a = (*surface)[i].position;
                    const auto b = (*surface)[i + 1].position;
                    const auto c = (*surface)[i + 2].position;
                    require(glm::dot(glm::cross(b - a, c - a), (*surface)[i].normal) > 0,
                            "shard triangle faces inward");
                    volume += glm::dot(a, glm::cross(b, c)) / 6.f;
                }
            }
        }
        const float sphereVolume = 4.f / 3 * 3.14159265359f * radius * radius * radius;
        near(volume, sphereVolume, sphereVolume * .05f, "shards do not fill the original ball");
        const auto first = system.shards().front();
        const auto count = system.shards().size();
        system.breakSphere(center, radius, {0, 0, 1}, 7);
        require(system.shards().size() == count, "repeated contact duplicated shards");
        system.update(.2f);
        require(system.shards().front().position != first.position && system.shards().front().orientation != first.orientation,
                "shards neither move nor spin");
        near(system.shards().front().velocity.y, first.velocity.y - 9.81f * .2f, 1e-5f,
             "debris does not respond to gravity");
        system.update(3.f);
        require(system.shards().empty() && system.shattered(), "debris survived or intact ball reappeared");
        system.reset();
        require(!system.shattered(), "restart did not restore the ball");
        system.breakSphere(center, radius, {0, 0, 1}, 7);
        require(system.shards().front().position == first.position && system.shards().front().velocity == first.velocity,
                "same seed did not reproduce the break");
    });
    test("Runner collision emits sparks and enters failure once", [] {
        Simulation s;
        s.parameters.trailEnabled = false;
        s.reset(Scenario::Runner);
        s.start();
        auto &b = s.world.bodies[0];
        b.position = {-2, .4501f, rowZ(18) + 1.2f};
        b.velocity = {0, 0, -runnerSpeed};
        for (int i = 0; i < 60 && s.state == RunState::Playing; ++i)
            s.tick(1.f / 120);
        require(s.state == RunState::Failed, "lethal collision did not fail");
        require(s.shatter.shattered() && !s.shatter.shards().empty(), "lethal contact did not shatter the ball");
        const auto firstShardPosition = s.shatter.shards().front().position;
        require(s.impactCount == 1 && !s.particles.particles().empty(),
                "collision burst missing or duplicated");
        for (const auto &p : s.particles.particles())
            require(p.startColor.r > 1 && p.startColor.b > 1 &&
                    p.startColor.r > p.startColor.g * 2 && p.startColor.b > p.startColor.g * 2 &&
                    p.endColor.r > p.endColor.g * 2 && p.endColor.b > p.endColor.g * 2 && p.position.y > .7f,
                    "impact particles lack visible emission height or lose their pink-purple hue");
        for (int i = 0; i < 30; ++i) s.tick(1.f / 120);
        require(!s.particles.particles().empty() && s.impactCount == 1,
                "impact particles vanished too early or the collision repeated");
        require(!s.shatter.shards().empty() && s.shatter.shards().front().position != firstShardPosition,
                "debris stopped animating on the failure screen");
        for (int i = 0; i < 1200; ++i) s.tick(1.f / 120);
        require(s.particles.particles().empty(), "impact particles did not expire after failure");
        require(s.shatter.shattered(), "broken ball reappeared after debris landed");
        require(!s.shatter.shards().empty(), "no fragments remained on the actual course");
        s.reset(Scenario::Runner);
        require(!s.shatter.shattered() && s.shatter.shards().empty(), "restart left stale shatter state");
        s.start();
        for (const auto &obstacle : s.world.boxes) {
            if (!obstacle.lethal || std::abs(obstacle.baseCenter.z - rowZ(18)) > .01f) continue;
            auto &player = s.world.bodies[0];
            player.position = obstacle.center + glm::vec3(obstacle.halfSize.x + player.radius - .001f,
                                                         .4501f - obstacle.center.y, 0);
            player.velocity.x = -.05f;
            break;
        }
        s.tick(1.f / 120);
        require(s.state == RunState::Failed && s.impactCount == 1 && !s.particles.particles().empty(),
                "a gentle lethal contact failed without a visible particle burst");
        require(s.shatter.shattered(), "a gentle lethal contact did not break the ball");
    });
    test("Shards bounce, respect their rotated mesh and settle on a solid platform", [] {
        const std::vector<Box> ground = {makeBox({0, -.3f, 0}, {20, .3f, 20})};
        ShatterSystem system;
        system.breakSphere({0, 1.1f, 0}, .45f, {0, 0, 1}, 7);
        bool bounced = false;
        for (int step = 0; step < 720; ++step) {
            std::vector<float> previousVelocity;
            for (const auto &shard : system.shards()) previousVelocity.push_back(shard.velocity.y);
            system.update(1.f / 120, ground);
            require(system.shards().size() == previousVelocity.size(), "supported fragment disappeared");
            for (std::size_t i = 0; i < system.shards().size(); ++i) {
                const auto &shard = system.shards()[i];
                bounced = bounced || (previousVelocity[i] < -.4f && shard.velocity.y > .1f);
                for (const auto &vertex : shard.collisionVertices)
                    require((shard.position + shard.orientation * vertex).y >= -.002f,
                            "rotating fragment penetrated the road");
            }
        }
        require(bounced, "debris never bounced on impact");
        int sleeping = 0;
        for (const auto &shard : system.shards()) if (shard.sleeping) ++sleeping;
        std::cout << "      " << sleeping << "/" << system.shards().size() << " debris pieces sleeping\n";
        require(sleeping == static_cast<int>(system.shards().size()), "debris did not settle after six seconds");
        const auto position = system.shards().front().position;
        const auto orientation = system.shards().front().orientation;
        system.update(5.f, ground);
        require(system.shards().front().position == position && system.shards().front().orientation == orientation,
                "settled pieces moved or vanished on the failure screen");
    });
    test("Debris falls through gaps and beyond platform edges", [] {
        const std::vector<Box> ground = {makeBox({-2, -.3f, 0}, {.8f, .3f, 20}),
                                         makeBox({2, -.3f, 0}, {.8f, .3f, 20})};
        for (const glm::vec3 origin : {glm::vec3(0, 1, 0), glm::vec3(6, 1, 0)}) {
            ShatterSystem system;
            system.breakSphere(origin, .45f, {0, 0, 1}, 7);
            for (int i = 0; i < 90; ++i) system.update(1.f / 120, ground);
            bool fell = false;
            for (const auto &shard : system.shards()) fell = fell || shard.position.y < -.6f;
            require(fell, "an invisible floor caught debris over empty space");
        }
    });
    test("Updated game demonstrations use fixed speed and ignore demo physics settings", [] {
        for (const auto scenario : {Scenario::Gap, Scenario::SpikeImpact, Scenario::MovingSpike, Scenario::TrailLab}) {
            Simulation s;
            s.parameters.mass = 10;
            s.parameters.gravity = 0;
            s.parameters.restitution = 1;
            s.reset(scenario);
            const float startZ = s.world.bodies[0].position.z;
            for (int i = 0; i < 30; ++i) s.tick(1.f / 120);
            near(s.world.bodies[0].mass, 1, 0, "game demo mass changed");
            near(s.world.gravity.y, -9.81f, 1e-5f, "game demo gravity changed");
            near(s.world.bodies[0].restitution, 0, 0, "game ball started bouncing");
            near(s.world.bodies[0].velocity.z, -runnerSpeed, 1e-5f, "game demo speed differs from actual game");
            near(s.world.bodies[0].position.z, startZ - runnerSpeed * .25f, .001f, "demo timing is incorrect");
        }
    });
    test("Fixed-speed cliff demo loses support and fails without shattering", [] {
        Simulation s;
        s.reset(Scenario::Gap);
        bool supported = false, fell = false;
        for (int i = 0; i < 400 && s.state == RunState::Playing; ++i) {
            s.tick(1.f / 120);
            const auto &b = s.world.bodies[0];
            supported = supported || (s.visualTime > .5 && std::abs(b.position.y - .4501f) < .01f);
            fell = fell || b.position.y < -.5f;
        }
        require(supported && fell && s.state == RunState::Failed && !s.shatter.shattered() && s.impactCount == 0,
                "cliff demo no longer demonstrates a supported approach followed by a real fall");
    });
    test("Fixed and moving spiked-obstacle demos break once and leave resting debris", [] {
        for (const auto scenario : {Scenario::SpikeImpact, Scenario::MovingSpike}) {
            Simulation s;
            s.reset(scenario);
            const auto originalBox = s.world.boxes.back().center;
            for (int i = 0; i < 400 && s.state == RunState::Playing; ++i) s.tick(1.f / 120);
            require(s.state == RunState::Failed && s.shatter.shattered() && s.impactCount == 1,
                    "spike demonstration did not produce one lethal collision");
            if (scenario == Scenario::MovingSpike)
                require(s.world.boxes.back().center != originalBox, "moving spike stayed still");
            for (int i = 0; i < 840; ++i) s.tick(1.f / 120);
            bool resting = false;
            for (const auto &shard : s.shatter.shards()) resting = resting || shard.sleeping;
            require(resting && s.impactCount == 1 && s.particles.particles().empty(),
                    "spike demo did not settle or kept emitting collision sparks");
        }
    });
    test("Manual bursts cannot emit after shattering, falling or completion; reset restores them", [] {
        Simulation s;
        s.reset(Scenario::SpikeImpact);
        for (int i = 0; i < 400 && s.state == RunState::Playing; ++i) s.tick(1.f / 120);
        require(s.state == RunState::Failed && s.shatter.shattered(), "missing lethal spike collision");
        const auto count = s.particles.particles().size();
        const auto dropped = s.particles.dropped();
        for (int i = 0; i < 8; ++i) s.triggerBurst();
        require(s.particles.particles().size() == count && s.particles.dropped() == dropped,
                "burst added particles immediately after collision");
        for (int i = 0; i < 360; ++i) s.tick(1.f / 120);
        s.triggerBurst();
        require(s.particles.particles().empty(), "burst restarted emission after collision particles expired");
        s.reset(Scenario::ShardLanding);
        s.triggerBurst();
        require(s.particles.particles().empty(), "already shattered ball emitted a burst");
        s.reset(Scenario::Gap);
        for (int i = 0; i < 600 && s.state == RunState::Playing; ++i) s.tick(1.f / 120);
        for (int i = 0; i < 180; ++i) s.tick(1.f / 120);
        s.triggerBurst();
        require(s.state == RunState::Failed && s.particles.particles().empty(), "fallen ball emitted a burst");
        s.reset(Scenario::TrailLab);
        for (int i = 0; i < 800; ++i) s.tick(1.f / 120);
        s.triggerBurst();
        require(s.state == RunState::Complete && s.particles.particles().empty(), "completed run emitted a burst");
        s.reset(Scenario::ParticleBurst);
        for (int i = 0; i < 240; ++i) s.tick(1.f / 120);
        s.triggerBurst();
        require(!s.particles.particles().empty(), "reset did not restore live demonstration bursts");
    });
    test("Isolated burst matches game collision particles and expires without re-emission", [] {
        Simulation impact, isolated;
        impact.parameters.trailEnabled = false;
        impact.reset(Scenario::SpikeImpact);
        for (int i = 0; i < 400 && impact.state == RunState::Playing; ++i) impact.tick(1.f / 120);
        isolated.reset(Scenario::ParticleBurst);
        const auto &actual = impact.particles.particles();
        const auto &sample = isolated.particles.particles();
        require(!actual.empty() && actual.size() == sample.size(), "particle demo does not match collision population");
        for (std::size_t i = 0; i < sample.size(); ++i)
            require(actual[i].startColor == sample[i].startColor && actual[i].endColor == sample[i].endColor &&
                    actual[i].startSize == sample[i].startSize && actual[i].lifetime == sample[i].lifetime,
                    "particle demo settings differ from the real collision");
        const auto initial = sample.front();
        isolated.tick(.1f);
        const auto &faded = isolated.particles.particles().front();
        require(faded.alpha() < initial.alpha() && faded.size() < initial.size() &&
                faded.color().r > faded.color().g * 2 && faded.color().b > faded.color().g * 2,
                "impact particles do not shrink/fade in pink-purple");
        for (int i = 0; i < 240; ++i) isolated.tick(1.f / 120);
        require(isolated.particles.particles().empty() && !isolated.shatter.shattered(),
                "isolated burst kept emitting or unexpectedly shattered the emitter");
        isolated.triggerBurst();
        require(!isolated.particles.particles().empty(), "manual burst did not repeat the test");
    });
    test("Moving particle showcase can burst without interrupting the ball or trail", [] {
        Simulation s;
        s.reset(Scenario::TrailLab);
        for (int i = 0; i < 60; ++i) s.tick(1.f / 120);
        const auto position = s.world.bodies[0].position;
        const auto velocity = s.world.bodies[0].velocity;
        const auto count = s.particles.particles().size();
        s.triggerBurst();
        require(s.particles.particles().size() == count + 48 && s.manualBurstCount == 1,
                "moving showcase did not emit a manual burst");
        require(s.world.bodies[0].position == position && s.world.bodies[0].velocity == velocity &&
                s.state == RunState::Playing && !s.shatter.shattered(), "burst interrupted or shattered the ball");
        s.parameters.trailEnabled = false;
        for (int i = 0; i < 180; ++i) s.tick(1.f / 120);
        require(s.particles.particles().empty(), "moving burst did not expire");
        s.triggerBurst();
        require(s.particles.particles().size() == 48 && s.manualBurstCount == 2,
                "trail toggle prevented independent bursts");
        s.reset(Scenario::TrailLab);
        require(s.manualBurstCount == 0 && s.particles.particles().empty(), "burst display did not reset");
    });
    test("Trail demo keeps game palette and disabling it expires existing particles", [] {
        Simulation s;
        s.reset(Scenario::TrailLab);
        for (int i = 0; i < 90; ++i) s.tick(1.f / 120);
        require(!s.particles.particles().empty(), "trail demonstration produced no particles");
        bool left = false, right = false, upward = false;
        for (const auto &p : s.particles.particles()) {
            require(p.startColor.r > p.startColor.g * 2 && p.startColor.b > p.startColor.g * 2 &&
                    p.style == ParticleStyle::Spray && p.velocity.z > 0 && p.acceleration.y < 0,
                    "trail lost its palette, rearward spray or gravity");
            left |= p.velocity.x < -.6f;
            right |= p.velocity.x > .6f;
            upward |= p.velocity.y > .8f;
        }
        require(left && right && upward, "trail did not scatter upward and toward both sides");
        s.parameters.trailEnabled = false;
        for (int i = 0; i < 180; ++i) s.tick(1.f / 120);
        require(s.particles.particles().empty() && s.state == RunState::Playing,
                "trail could not be inspected and disabled at the current game speed");
    });
    test("Particle laboratory respects capacity and reproduces/reset seeds", [] {
        Simulation s;
        s.parameters.emissionRate = 3000;
        s.parameters.particleLimit = 32;
        s.reset(Scenario::ParticleLab);
        s.tick(.1f);
        require(s.particles.particles().size() == 32 && s.particles.dropped() > 0,
                "capacity stress test did not bound the population and count dropped particles");
        const auto first = s.particles.particles().front();
        s.reset(Scenario::ParticleLab);
        require(s.particles.dropped() == 0 && s.particles.particles().empty(), "reset retained particle statistics");
        s.tick(.1f);
        require(s.particles.particles().front().position == first.position &&
                s.particles.particles().front().velocity == first.velocity, "same particle seed did not repeat");
        ++s.parameters.seed;
        s.reset(Scenario::ParticleLab);
        s.tick(.1f);
        require(s.particles.particles().front().velocity != first.velocity, "new particle seed produced the same spray");
    });
    test("Disabled or full particle emitters cannot prevent ball shattering", [] {
        Simulation s;
        s.parameters.particleLimit = 0;
        s.parameters.trailEnabled = false;
        s.parameters.emissionRate = 0;
        s.reset(Scenario::SpikeImpact);
        for (int i = 0; i < 400 && s.state == RunState::Playing; ++i) s.tick(1.f / 120);
        require(s.state == RunState::Failed && s.shatter.shattered() && !s.shatter.shards().empty() &&
                s.particles.particles().empty(), "particle settings altered lethal collision or solid debris");
    });
    test("Playable course has a complete physically simulated route", [] {
        Simulation s;
        s.reset(Scenario::Runner);
        s.start();
        for (int i = 0; i < 9000 && s.state == RunState::Playing; ++i) {
            const auto &b = s.world.bodies[0];
            const float target = routeTarget(b.position.z);
            s.steering = glm::clamp((target - b.position.x) * 3.f - b.velocity.x / runnerTempo, -1.f, 1.f);
            s.tick(1.f / 120);
        }
        require(s.state == RunState::Complete, "reference steering did not complete the course");
        require(s.progress() == 1, "finish progress");
    });
    test("Obstacle rows have solid support across their entire motion", [] {
        Simulation s;
        s.reset(Scenario::Runner);
        int fullWidth = 0, local = 0;
        for (const auto &obstacle : s.world.boxes) {
            if (!obstacle.lethal) continue;
            const float left = obstacle.baseCenter.x - std::abs(obstacle.amplitude.x) - obstacle.halfSize.x;
            const float right = obstacle.baseCenter.x + std::abs(obstacle.amplitude.x) + obstacle.halfSize.x;
            for (int lane = -1; lane <= 1; ++lane) {
                if (right < lane * 2.f - .98f || left > lane * 2.f + .98f) continue;
                bool supported = false;
                for (const auto &tile : s.world.boxes)
                    if (!tile.lethal && std::abs(tile.center.z - obstacle.baseCenter.z) < .01f &&
                        std::abs(tile.center.x - lane * 2.f) < .01f &&
                        tile.halfSize.z > obstacle.halfSize.z)
                        supported = true;
                require(supported, "obstacle crosses a missing tile");
            }
            if (std::abs(obstacle.amplitude.x) >= 1.5f) ++fullWidth;
            else if (obstacle.amplitude.x != 0) ++local;
        }
        require(fullWidth >= 6 && local >= 3, "course lacks full-width and localized moving obstacles");
    });
    test("Moving obstacles reach intended lanes and avoid the excluded lane", [] {
        Simulation s;
        s.reset(Scenario::Runner);
        for (const auto &obstacle : s.world.boxes) {
            if (!obstacle.lethal || obstacle.amplitude.x == 0) continue;
            const CourseEvent *event = nullptr;
            for (const auto &candidate : courseEvents)
                if (hasMover(candidate.kind) && std::abs(obstacle.baseCenter.z - rowZ(candidate.row)) < .01f)
                    event = &candidate;
            require(event != nullptr, "moving obstacle has no course event");
            for (int lane = -1; lane <= 1; ++lane) {
                PhysicsWorld w;
                w.gravity = glm::vec3(0);
                w.boxes.push_back(obstacle);
                w.bodies.push_back(makeBody({lane * 2.f, .7f, obstacle.center.z}));
                bool hit = false;
                for (int i = 0; i < 600 && !hit; ++i) {
                    w.step(1.f / 120);
                    for (const auto &contact : w.contacts) hit = hit || contact.lethal;
                }
                const int excluded = event->kind == Hazard::BlockSweep ? event->fixedLane : event->gapLane;
                const bool intended = event->kind == Hazard::Sweep || lane != excluded;
                require(hit == intended, "mover does not traverse its intended lanes safely");
            }
        }
    });
    test("Fixed-speed route is reachable with discrete keys and timing margin", [] {
        float minimumClearance = 100;
        for (int inputSteps : {2, 4, 6})
            for (float offset : {-.1f, 0.f, .1f})
                for (float delay : {0.f, .05f}) {
                    Simulation s;
                    s.parameters.trailEnabled = false;
                    s.reset(Scenario::Runner);
                    s.start();
                    float lastPassX = 0;
                    int passes = 0, largeChanges = 0, lateLargeChanges = 0, smallChanges = 0, holds = 0;
                    for (int i = 0; i < 6000 && s.state == RunState::Playing; ++i) {
                        const auto &b = s.world.bodies[0];
                        if (i % inputSteps == 0) {
                            const float target = routeTarget(b.position.z + runnerSpeed * delay) + offset;
                            const float error = target - b.position.x - b.velocity.x / steeringDamping;
                            s.steering = error > .12f ? 1.f : error < -.12f ? -1.f : 0.f;
                        }
                        s.tick(1.f / 120);
                        if (s.state == RunState::Failed || b.position.y < .43f)
                            throw std::runtime_error("route failed at z=" + std::to_string(b.position.z) +
                                ", input steps=" + std::to_string(inputSteps) + ", offset=" +
                                std::to_string(offset) + ", delay=" + std::to_string(delay));
                        if (s.state == RunState::Playing)
                            near(b.velocity.z, -runnerSpeed, .001f, "forward speed changed");
                        for (const auto &event : courseEvents) {
                            if (b.previousPosition.z <= rowZ(event.row) || b.position.z > rowZ(event.row)) continue;
                            if (passes > 0) {
                                const float change = std::abs(b.position.x - lastPassX);
                                if (change > 3.4f) {
                                    ++largeChanges;
                                    if (event.row >= 69) ++lateLargeChanges;
                                }
                                else if (change > 1.2f && change < 2.8f) ++smallChanges;
                                else if (change < .35f) ++holds;
                            }
                            lastPassX = b.position.x;
                            ++passes;
                        }
                        for (const auto &obstacle : s.world.boxes) {
                            if (!obstacle.lethal || std::abs(obstacle.center.z - b.position.z) > 4) continue;
                            const glm::vec3 delta = b.position - obstacle.center;
                            minimumClearance = std::min(minimumClearance,
                                glm::length(delta - glm::clamp(delta, -obstacle.halfSize, obstacle.halfSize)) - b.radius);
                        }
                    }
                    require(s.state == RunState::Complete && s.impactCount == 0,
                            "discrete keyboard route did not finish cleanly");
                    require(largeChanges >= 3 && smallChanges >= 6 && holds >= 2,
                            "route lacks a mix of large turns, small turns and holds");
                    require(lateLargeChanges >= 2, "finish section lacks full-width direction changes");
                }
        require(minimumClearance > .08f, "route needs more obstacle clearance");
        std::cout << "      18 keyboard runs; minimum obstacle clearance " << minimumClearance << " m\n";
    });
    test("Moving encounters require mixed responses rather than one universal dodge", [] {
        int holdPasses = 0, turnHits = 0, toward = 0, away = 0;
        for (std::size_t index = 1; index < courseEvents.size(); ++index) {
            const auto &event = courseEvents[index];
            if (!hasMover(event.kind)) continue;
            const int incomingLane = courseEvents[index - 1].safeLane;
            Simulation s;
            s.parameters.trailEnabled = false;
            s.reset(Scenario::Runner);
            s.start();
            bool hitSweeper = false;
            bool observed = false;
            const float exitDistance = hasGap(event.kind) ? (gapRows - 1) * 4.f + 2.6f : 2.f;
            for (int i = 0; i < 6000 && s.state == RunState::Playing &&
                 s.world.bodies[0].position.z > rowZ(event.row) - exitDistance; ++i) {
                const auto &b = s.world.bodies[0];
                if (!observed && b.position.z <= rowZ(event.row) + 16.f) {
                    observed = true;
                    if (incomingLane != event.safeLane)
                        for (const auto &obstacle : s.world.boxes) {
                            if (!obstacle.lethal || obstacle.amplitude.x == 0 ||
                                std::abs(obstacle.baseCenter.z - rowZ(event.row)) > .01f) continue;
                            const float direction = (event.safeLane - incomingLane) *
                                                    (obstacle.center.x - incomingLane * 2.f);
                            if (direction > 0) ++toward;
                            else if (direction < 0) ++away;
                        }
                }
                const float target = b.position.z > rowZ(event.row) + 16.f
                                         ? routeTarget(b.position.z) : incomingLane * 2.f;
                const float error = target - b.position.x - b.velocity.x / steeringDamping;
                s.steering = error > .12f ? 1.f : error < -.12f ? -1.f : 0.f;
                s.tick(1.f / 120);
                hitSweeper = hitSweeper || (hasGap(event.kind) && b.position.y < .1f);
                for (const auto &contact : s.world.contacts) {
                    if (!contact.lethal || contact.otherIsBody) continue;
                    const auto &obstacle = s.world.boxes[contact.other];
                    hitSweeper = hitSweeper || std::abs(obstacle.baseCenter.z - rowZ(event.row)) < .01f;
                }
            }
            if (incomingLane == event.safeLane) {
                if (hitSweeper || s.state == RunState::Failed ||
                    s.world.bodies[0].position.z > rowZ(event.row) - 1.3f)
                    throw std::runtime_error("intended hold was not safe at sweeper row " + std::to_string(event.row));
                ++holdPasses;
            } else {
                if (!hitSweeper)
                    throw std::runtime_error("turn was not needed at sweeper row " + std::to_string(event.row));
                ++turnHits;
            }
        }
        require(holdPasses >= 2 && turnHits >= 5 && toward >= 2 && away >= 1,
                "sweeper approaches lack stay/turn and toward/away variety");
        std::cout << "      Sweeper responses: " << holdPasses << " holds, " << turnHits
                  << " turns; " << toward << " toward visible obstacle, " << away << " away\n";
    });
    test("Compound hazards have distinct effective components and a supported safe lane", [] {
        Simulation source;
        source.reset(Scenario::Runner);
        int tested = 0;
        for (const auto &event : courseEvents) {
            if (event.kind != Hazard::BlockSweep && event.kind != Hazard::GapBlock &&
                event.kind != Hazard::GapSweep) continue;
            ++tested;
            for (int lane = -1; lane <= 1; ++lane) {
                PhysicsWorld w;
                w.time = event.row * 4.0 / runnerSpeed - .65;
                for (const auto &obstacle : source.world.boxes)
                    if (!obstacle.lethal || std::abs(obstacle.baseCenter.z - rowZ(event.row)) < .01f)
                        w.boxes.push_back(obstacle);
                w.bodies.push_back(makeBody({lane * 2.f, .4501f, rowZ(event.row) + runnerSpeed * .65f},
                                           {0, 0, -runnerSpeed}));
                w.bodies[0].restitution = 0;
                bool fixedHit = false, movingHit = false, fell = false;
                for (int i = 0; i < 156 && !fixedHit && !movingHit && !fell; ++i) {
                    w.bodies[0].velocity.z = -runnerSpeed;
                    w.step(1.f / 120);
                    fell = w.bodies[0].position.y < .1f;
                    for (const auto &contact : w.contacts) {
                        if (!contact.lethal) continue;
                        if (w.boxes[contact.other].amplitude.x == 0) fixedHit = true;
                        else movingHit = true;
                    }
                }
                if (lane == event.safeLane)
                    require(!fixedHit && !movingHit && !fell && w.bodies[0].position.y > .43f,
                            "compound hazard has no supported safe passage");
                else if (hasGap(event.kind) && lane == event.gapLane)
                    require(fell && !fixedHit && !movingHit, "gap component is redundant or covered by an obstacle");
                else if (hasMover(event.kind) && lane == event.movingLane)
                    require(movingHit && !fixedHit, "local moving obstacle does not protect its own lane");
                else
                    require(fixedHit && !movingHit, "fixed obstacle does not contribute independently");
            }
        }
        require(tested >= 6, "course lacks mixed obstacle encounters");
    });
    test("Demo physics settings cannot change the fixed runner or replay timing", [] {
        Simulation first, replay;
        first.reset(Scenario::Runner);
        replay.parameters.mass = 10;
        replay.parameters.gravity = 0;
        replay.parameters.restitution = 1;
        replay.reset(Scenario::Runner);
        first.start(); replay.start();
        for (int i = 0; i < 300; ++i) {
            first.tick(1.f / 120);
            replay.tick(1.f / 120);
        }
        require(first.world.bodies[0].position == replay.world.bodies[0].position,
                "demo controls changed the runner");
        near(first.world.bodies[0].position.z, 2.f - runnerSpeed * 2.5f, .002f, "fixed travel distance");
        for (std::size_t i = 0; i < first.world.boxes.size(); ++i)
            require(first.world.boxes[i].center == replay.world.boxes[i].center,
                    "replay changed the sweeper schedule");
    });
    test("Disabling continuous emitters lets the complete population expire", [] {
        Simulation s;
        s.reset(Scenario::ParticleLab);
        for (int i = 0; i < 120; ++i)
            s.tick(1.f / 120);
        require(!s.particles.particles().empty(), "continuous emitters produced nothing");
        s.parameters.trailEnabled = false;
        for (int i = 0; i < 300; ++i)
            s.tick(1.f / 120);
        require(s.particles.particles().empty(), "disabled emitters kept particles alive");
    });
    test("Invalid physical mass and timestep are rejected", [] {
        PhysicsWorld w;
        w.bodies.push_back(makeBody({0, 0, 0}));
        w.bodies[0].mass = 0;
        bool mass = false, time = false;
        try {
            w.step(.01f);
        } catch (const std::invalid_argument &) {
            mass = true;
        }
        try {
            w.step(0);
        } catch (const std::invalid_argument &) {
            time = true;
        }
        require(mass && time, "invalid inputs accepted");
    });
    std::cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
