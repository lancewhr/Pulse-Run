#include "physics.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace pulse {

void PhysicsWorld::clear() {
    bodies.clear();
    boxes.clear();
    contacts.clear();
    time = 0;
    lastSubsteps = 1;
}

bool PhysicsWorld::sphereBox(const Body &body, const Box &box, glm::vec3 &normal, float &depth) {
    const glm::vec3 local = body.position - box.center;
    const glm::vec3 nearest = glm::clamp(local, -box.halfSize, box.halfSize);
    const glm::vec3 difference = local - nearest;
    const float squared = glm::dot(difference, difference);
    if (squared > body.radius * body.radius)
        return false;
    if (squared > 1e-12f) {
        const float distance = std::sqrt(squared);
        normal = difference / distance;
        depth = body.radius - distance;
    } else {
        const glm::vec3 distances = box.halfSize - glm::abs(local);
        int axis = distances.x < distances.y ? 0 : 1;
        if (distances.z < distances[axis])
            axis = 2;
        normal = glm::vec3(0);
        normal[axis] = local[axis] >= 0 ? 1.f : -1.f;
        depth = body.radius + distances[axis];
    }
    return true;
}

void PhysicsWorld::record(const Contact &contact) {
    for (auto &old : contacts) {
        if (old.body == contact.body && old.other == contact.other &&
            old.otherIsBody == contact.otherIsBody) {
            if (contact.impactSpeed > old.impactSpeed)
                old = contact;
            return;
        }
    }
    contacts.push_back(contact);
}

void PhysicsWorld::resolveBox(std::size_t index, std::size_t boxIndex) {
    Body &b = bodies[index];
    const Box &box = boxes[boxIndex];
    glm::vec3 n;
    float depth;
    if (!sphereBox(b, box, n, depth))
        return;
    const glm::vec3 point = b.position - n * b.radius;
    b.position += n * (depth + 1e-5f);
    glm::vec3 relative = b.velocity - box.velocity;
    const float incoming = glm::dot(relative, n);
    if (incoming < 0) {
        const float e = incoming < -1.f ? b.restitution : 0.f;
        const float normalChange = -(1.f + e) * incoming;
        b.velocity += normalChange * n;
        const glm::vec3 tangent = relative - incoming * n;
        const float tangentSpeed = glm::length(tangent);
        if (tangentSpeed > 1e-7f)
            b.velocity -=
                tangent / tangentSpeed * std::min(tangentSpeed, b.friction * normalChange);
    }
    record({index, boxIndex, point, n, std::max(0.f, -incoming), false, box.lethal});
}

void PhysicsWorld::resolvePair(std::size_t first, std::size_t second) {
    Body &a = bodies[first], &b = bodies[second];
    const glm::vec3 delta = a.position - b.position;
    const float distance = glm::length(delta), radius = a.radius + b.radius;
    if (distance > radius)
        return;
    const glm::vec3 n = distance > 1e-7f ? delta / distance : glm::vec3(1, 0, 0);
    const float invA = 1.f / a.mass, invB = 1.f / b.mass, inverseSum = invA + invB;
    const glm::vec3 correction = n * ((radius - distance + 1e-5f) / inverseSum);
    a.position += correction * invA;
    b.position -= correction * invB;
    const float incoming = glm::dot(a.velocity - b.velocity, n);
    if (incoming < 0) {
        const float e = incoming < -1.f ? std::min(a.restitution, b.restitution) : 0.f;
        const float impulse = -(1.f + e) * incoming / inverseSum;
        a.velocity += n * (impulse * invA);
        b.velocity -= n * (impulse * invB);
    }
    record({first, second, a.position - n * a.radius, n, std::max(0.f, -incoming), true, false});
}

void PhysicsWorld::step(float dt) {
    if (!std::isfinite(dt) || dt <= 0 || dt > .1f)
        throw std::invalid_argument("Physics timestep must be in (0, 0.1].");
    contacts.clear();
    float minRadius = 1, maxSpeed = 0, colliderSpeed = 0;
    for (auto &b : bodies) {
        b.previousPosition = b.position;
        if (!b.enabled)
            continue;
        if (!(b.mass > 0) || !(b.radius > 0))
            throw std::invalid_argument("Mass and radius must be positive.");
        minRadius = std::min(minRadius, b.radius);
        maxSpeed = std::max(maxSpeed,
                            glm::length(b.velocity) + glm::length(gravity + b.force / b.mass) * dt);
    }
    for (const auto &box : boxes)
        colliderSpeed =
            std::max(colliderSpeed, glm::length(box.amplitude) * std::abs(box.angularSpeed));
    const float required = std::ceil((2 * maxSpeed + colliderSpeed) * dt / (.25f * minRadius));
    if (!std::isfinite(required) || required > 2048)
        throw std::runtime_error("Physics speed exceeds supported substep budget.");
    lastSubsteps = std::max(1, static_cast<int>(required));
    const float h = dt / lastSubsteps;
    for (int s = 0; s < lastSubsteps; ++s) {
        time += h;
        for (auto &box : boxes) {
            const float angle = static_cast<float>(time * box.angularSpeed + box.phase);
            box.center = box.baseCenter + box.amplitude * std::sin(angle);
            box.velocity = box.amplitude * (box.angularSpeed * std::cos(angle));
        }
        for (auto &b : bodies)
            if (b.enabled) {
                b.velocity += (gravity + b.force / b.mass) * h;
                b.position += b.velocity * h;
            }
        for (int iteration = 0; iteration < 4; ++iteration) {
            for (std::size_t i = 0; i < bodies.size(); ++i)
                if (bodies[i].enabled) {
                    for (std::size_t j = 0; j < boxes.size(); ++j)
                        resolveBox(i, j);
                    for (std::size_t j = i + 1; j < bodies.size(); ++j)
                        if (bodies[j].enabled)
                            resolvePair(i, j);
                }
        }
    }
    for (auto &b : bodies)
        b.force = glm::vec3(0);
}

} // namespace pulse
