#pragma once

#include <cstddef>
#include <glm/glm.hpp>
#include <vector>

namespace pulse {

struct Body {
    glm::vec3 position{0}, previousPosition{0}, velocity{0}, force{0};
    float mass = 1, radius = .45f, restitution = .5f, friction = .15f;
    glm::vec3 color{.15f, .8f, 1};
    bool enabled = true;
};

struct Box {
    glm::vec3 center{0}, halfSize{1}, baseCenter{0}, amplitude{0}, velocity{0};
    glm::vec3 color{.12f, .2f, .32f};
    float angularSpeed = 0, phase = 0;
    bool lethal = false;
};

struct Contact {
    std::size_t body = 0, other = 0;
    glm::vec3 position{0}, normal{0};
    float impactSpeed = 0;
    bool otherIsBody = false, lethal = false;
};

class PhysicsWorld {
  public:
    glm::vec3 gravity{0, -9.81f, 0};
    std::vector<Body> bodies;
    std::vector<Box> boxes;
    std::vector<Contact> contacts;
    double time = 0;
    int lastSubsteps = 1;
    void clear();
    void step(float dt);
    static bool sphereBox(const Body &body, const Box &box, glm::vec3 &normal, float &depth);

  private:
    void resolveBox(std::size_t body, std::size_t box);
    void resolvePair(std::size_t first, std::size_t second);
    void record(const Contact &contact);
};

class FixedClock {
  public:
    static constexpr double stepSize = 1.0 / 120.0;
    template <class F> int advance(double elapsed, F step) {
        if (!(elapsed >= 0) || elapsed > 1e6)
            return 0;
        accumulator += elapsed > .25 ? .25 : elapsed;
        int count = 0;
        while (accumulator + 1e-12 >= stepSize) {
            step(static_cast<float>(stepSize));
            accumulator -= stepSize;
            ++count;
        }
        return count;
    }
    void reset() { accumulator = 0; }
    double alpha() const { return accumulator / stepSize; }

  private:
    double accumulator = 0;
};

} // namespace pulse
