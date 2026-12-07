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
        for (int n = 0; n < 9; ++n) {
            s.reset(static_cast<Scenario>(n));
            s.start();
            s.triggerBurst();
            for (int i = 0; i < 60; ++i)
                s.tick(1.f / 120);
            s.reset(static_cast<Scenario>(n));
            require(s.world.time == 0 && s.visualTime == 0 && s.impactCount == 0 &&
                        s.particles.particles().empty(),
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
    test("Runner collision emits sparks and enters failure once", [] {
        Simulation s;
        s.reset(Scenario::Runner);
        s.start();
        auto &b = s.world.bodies[0];
        b.position = {-2, .7f, -36.8f};
        b.velocity = {0, 0, -7};
        for (int i = 0; i < 60 && s.state == RunState::Playing; ++i)
            s.tick(1.f / 120);
        require(s.state == RunState::Failed, "lethal collision did not fail");
        require(s.impactCount == 1 && !s.particles.particles().empty(),
                "collision burst missing or duplicated");
    });
    test("Playable course has a complete physically simulated route", [] {
        Simulation s;
        s.reset(Scenario::Runner);
        s.start();
        for (int i = 0; i < 9000 && s.state == RunState::Playing; ++i) {
            const auto &b = s.world.bodies[0];
            const float target = routeTarget(b.position.z);
            s.steering = glm::clamp((target - b.position.x) * 3.f - b.velocity.x, -1.f, 1.f);
            s.tick(1.f / 120);
        }
        require(s.state == RunState::Complete, "reference steering did not complete the course");
        require(s.progress() == 1, "finish progress");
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
