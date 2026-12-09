#include "shatter.h"
#include "utils/graphicsmath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>

namespace pulse {

namespace {

void addAxis(std::vector<glm::vec3> &axes, glm::vec3 axis) {
    const float lengthSquared = glm::dot(axis, axis);
    if (lengthSquared < 1e-10f) return;
    axis /= std::sqrt(lengthSquared);
    for (const auto &old : axes)
        if (std::abs(glm::dot(old, axis)) > .9999f) return;
    axes.push_back(axis);
}

void prepareCollider(BallShard &shard) {
    float volume = 0;
    glm::vec3 massCenter(0);
    for (const auto *surface : {&shard.shell, &shard.interior})
        for (std::size_t i = 0; i < surface->size(); i += 3) {
            const auto a = (*surface)[i].position;
            const auto b = (*surface)[i + 1].position;
            const auto c = (*surface)[i + 2].position;
            const float v = glm::dot(a, glm::cross(b, c)) / 6.f;
            massCenter += v * (a + b + c) * .25f;
            volume += v;
        }
    if (volume > 1e-9f) massCenter /= volume;
    else massCenter = glm::vec3(0);
    shard.position += massCenter;
    for (auto *surface : {&shard.shell, &shard.interior})
        for (auto &vertex : *surface) {
            vertex.position -= massCenter;
            bool duplicate = false;
            for (const auto &old : shard.collisionVertices)
                duplicate = duplicate || glm::length(old - vertex.position) < 1e-5f;
            if (!duplicate) shard.collisionVertices.push_back(vertex.position);
            shard.radius = std::max(shard.radius, glm::length(vertex.position));
        }
    shard.inverseInertia = 1.f / (.4f * shard.radius * shard.radius);
    const auto &points = shard.collisionVertices;
    for (std::size_t a = 0; a < points.size(); ++a)
        for (std::size_t b = a + 1; b < points.size(); ++b)
            for (std::size_t c = b + 1; c < points.size(); ++c) {
                auto normal = glm::cross(points[b] - points[a], points[c] - points[a]);
                const float length = glm::length(normal);
                if (length < 1e-6f) continue;
                normal /= length;
                bool positive = false, negative = false;
                for (const auto &point : points) {
                    const float distance = glm::dot(point - points[a], normal);
                    positive = positive || distance > 1e-5f;
                    negative = negative || distance < -1e-5f;
                }
                if (positive && negative) continue;
                addAxis(shard.collisionNormals, normal);
                addAxis(shard.collisionEdges, points[b] - points[a]);
                addAxis(shard.collisionEdges, points[c] - points[a]);
                addAxis(shard.collisionEdges, points[c] - points[b]);
            }
}

struct ShardContact {
    glm::vec3 normal{0}, point{0};
    float depth = 0;
};

bool collide(const BallShard &shard, const std::vector<glm::vec3> &vertices,
             const glm::mat3 &rotation, const Box &box, ShardContact &contact) {
    const glm::vec3 center = box.center - shard.position;
    if (glm::any(glm::greaterThan(glm::abs(center), box.halfSize + glm::vec3(shard.radius)))) return false;
    const std::array<glm::vec3, 3> basis = {glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1)};
    float minimumDepth = 1e10f;
    auto separated = [&](glm::vec3 axis) {
        const float lengthSquared = glm::dot(axis, axis);
        if (lengthSquared < 1e-8f) return false;
        axis /= std::sqrt(lengthSquared);
        float low = 1e10f, high = -1e10f;
        for (const auto &vertex : vertices) {
            const float distance = glm::dot(vertex, axis);
            low = std::min(low, distance);
            high = std::max(high, distance);
        }
        const float projectedCenter = glm::dot(center, axis);
        const float projectedRadius = glm::dot(box.halfSize, glm::abs(axis));
        const float positiveDepth = projectedCenter + projectedRadius - low;
        const float negativeDepth = high - projectedCenter + projectedRadius;
        if (positiveDepth < -.00015f || negativeDepth < -.00015f) return true;
        const float depth = std::max(0.f, std::min(positiveDepth, negativeDepth));
        if (depth < minimumDepth) {
            minimumDepth = depth;
            contact.normal = positiveDepth < negativeDepth ? axis : -axis;
        }
        return false;
    };
    for (const auto &axis : basis) if (separated(axis)) return false;
    for (const auto &axis : shard.collisionNormals) if (separated(rotation * axis)) return false;
    for (const auto &edge : shard.collisionEdges)
        for (const auto &axis : basis)
            if (separated(glm::cross(rotation * edge, axis))) return false;
    contact.depth = minimumDepth;
    float support = 1e10f;
    for (const auto &vertex : vertices) support = std::min(support, glm::dot(vertex, contact.normal));
    glm::vec3 point(0);
    int count = 0;
    for (const auto &vertex : vertices)
        if (glm::dot(vertex, contact.normal) < support + .002f) { point += vertex; ++count; }
    contact.point = glm::clamp(shard.position + point / float(count), box.center - box.halfSize,
                              box.center + box.halfSize);
    return true;
}

void resolve(BallShard &shard, const ShardContact &contact) {
    const auto &normal = contact.normal;
    shard.position += normal * (contact.depth + .00005f);
    const glm::vec3 arm = contact.point - shard.position;
    const auto contactVelocity = [&] { return shard.velocity + glm::cross(shard.angularVelocity, arm); };
    const auto impulse = [&](glm::vec3 value) {
        shard.velocity += value;
        shard.angularVelocity += glm::cross(arm, value) * shard.inverseInertia;
    };
    const float incoming = glm::dot(contactVelocity(), normal);
    if (incoming >= 0) return;
    const auto angularNormal = glm::cross(arm, normal);
    const float restitution = incoming < -1.f ? .28f : 0.f;
    const float normalImpulse = -(1 + restitution) * incoming /
        (1 + shard.inverseInertia * glm::dot(angularNormal, angularNormal));
    impulse(normal * normalImpulse);
    const glm::vec3 tangentVelocity = contactVelocity() - normal * glm::dot(contactVelocity(), normal);
    const float tangentSpeed = glm::length(tangentVelocity);
    if (tangentSpeed > 1e-7f) {
        const glm::vec3 tangent = tangentVelocity / tangentSpeed;
        const auto angularTangent = glm::cross(arm, tangent);
        const float frictionImpulse = std::min(.7f * normalImpulse,
            tangentSpeed / (1 + shard.inverseInertia * glm::dot(angularTangent, angularTangent)));
        impulse(-tangent * frictionImpulse);
    }
}

} // namespace

void ShatterSystem::reset() {
    m_shards.clear();
    m_shattered = false;
}

void ShatterSystem::breakSphere(glm::vec3 center, float radius, glm::vec3 impactNormal,
                                std::uint32_t seed) {
    if (m_shattered || !std::isfinite(radius) || radius <= 0) return;
    m_shattered = true;
    std::mt19937 random(seed ^ 0x53484152u);
    auto unit = [&] { return static_cast<float>(random() >> 8) / 16777216.f; };
    constexpr int slices = 8, bands = 4, subdivisions = 3;
    constexpr float pi = 3.14159265359f;
    std::array<float, slices + 1> longitude{};
    std::array<std::array<float, slices + 1>, bands + 1> latitude{};
    for (int x = 0; x < slices; ++x) {
        longitude[x] = 2 * pi * x / slices + (unit() - .5f) * .22f;
        for (int y = 0; y <= bands; ++y)
            latitude[y][x] = y == 0 ? 0 : y == bands ? pi
                : pi * y / bands + (unit() - .5f) * .22f;
    }
    longitude[slices] = longitude[0] + 2 * pi;
    for (int y = 0; y <= bands; ++y) latitude[y][slices] = latitude[y][0];
    impactNormal = glm::dot(impactNormal, impactNormal) > 1e-8f
        ? glm::normalize(impactNormal) : glm::vec3(0, 0, 1);
    m_shards.reserve(slices * bands);
    for (int y = 0; y < bands; ++y) {
        for (int x = 0; x < slices; ++x) {
            auto surface = [&](float u, float v) {
                const float phi = GraphicsMath::mix(longitude[x], longitude[x + 1], u);
                const float north = GraphicsMath::mix(latitude[y][x], latitude[y][x + 1], u);
                const float south = GraphicsMath::mix(latitude[y + 1][x], latitude[y + 1][x + 1], u);
                const float theta = GraphicsMath::mix(north, south, v);
                return radius * glm::vec3(std::sin(theta) * std::cos(phi), std::cos(theta),
                                          std::sin(theta) * std::sin(phi));
            };
            const glm::vec3 centroid = surface(.5f, .5f) * .7f;
            BallShard shard;
            shard.position = center + centroid;
            const auto radial = glm::normalize(centroid);
            shard.velocity = radial * (1.8f + unit() * 1.5f) +
                             impactNormal * (1.1f + unit() * .8f) + glm::vec3(0, 2.1f, 0);
            const float spinPhi = unit() * 2 * pi, spinY = unit() * 2 - 1;
            const float spinR = std::sqrt(std::max(0.f, 1 - spinY * spinY));
            const glm::vec3 spinAxis(spinR * std::cos(spinPhi), spinY, spinR * std::sin(spinPhi));
            shard.angularVelocity = spinAxis * ((unit() < .5f ? -1.f : 1.f) * (4.f + unit() * 7.f));
            auto triangle = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, bool shell) {
                glm::vec3 n = glm::cross(b - a, c - a);
                if (glm::dot(n, n) < 1e-12f) return;
                const auto outward = (a + b + c) / 3.f - (shell ? glm::vec3(0) : centroid);
                if (glm::dot(n, outward) < 0) {
                    std::swap(b, c);
                    n = -n;
                }
                n = glm::normalize(n);
                auto &vertices = shell ? shard.shell : shard.interior;
                for (const auto &p : {a, b, c})
                    vertices.push_back({p - centroid, shell ? glm::normalize(p) : n});
            };
            for (int v = 0; v < subdivisions; ++v)
                for (int u = 0; u < subdivisions; ++u) {
                    const float u0 = float(u) / subdivisions, u1 = float(u + 1) / subdivisions;
                    const float v0 = float(v) / subdivisions, v1 = float(v + 1) / subdivisions;
                    triangle(surface(u0, v0), surface(u1, v0), surface(u1, v1), true);
                    triangle(surface(u0, v0), surface(u1, v1), surface(u0, v1), true);
                }
            for (int i = 0; i < subdivisions; ++i) {
                const float a = float(i) / subdivisions, b = float(i + 1) / subdivisions;
                triangle({0, 0, 0}, surface(a, 0), surface(b, 0), false);
                triangle({0, 0, 0}, surface(a, 1), surface(b, 1), false);
                triangle({0, 0, 0}, surface(0, a), surface(0, b), false);
                triangle({0, 0, 0}, surface(1, a), surface(1, b), false);
            }
            prepareCollider(shard);
            m_shards.push_back(std::move(shard));
        }
    }
}

void ShatterSystem::update(float dt, const std::vector<Box> &terrain) {
    if (!std::isfinite(dt) || dt <= 0) return;
    const int steps = std::max(1, static_cast<int>(std::ceil(std::min(dt, 10.f) * 240.f)));
    const float h = std::min(dt, 10.f) / steps;
    for (auto &shard : m_shards) {
        shard.age += dt;
        if (shard.sleeping) continue;
        std::vector<const Box *> nearby;
        for (const auto &box : terrain) {
            const auto reach = glm::vec3(shard.radius + 9.81f * dt * dt) + glm::abs(shard.velocity) * dt;
            if (glm::all(glm::lessThanEqual(glm::abs(box.center - shard.position), box.halfSize + reach)))
                nearby.push_back(&box);
        }
        for (int step = 0; step < steps && !shard.sleeping; ++step) {
            shard.position += shard.velocity * h + glm::vec3(0, -4.905f * h * h, 0);
            shard.velocity.y -= 9.81f * h;
            const float spin = glm::length(shard.angularVelocity);
            if (spin > 1e-7f)
                shard.orientation = glm::normalize(glm::angleAxis(spin * h, shard.angularVelocity / spin) * shard.orientation);
            const auto rotation = glm::mat3_cast(shard.orientation);
            std::vector<glm::vec3> vertices;
            vertices.reserve(shard.collisionVertices.size());
            for (const auto &vertex : shard.collisionVertices) vertices.push_back(rotation * vertex);
            bool supported = false;
            for (int iteration = 0; iteration < 4; ++iteration)
                for (const auto *box : nearby) {
                    ShardContact contact;
                    if (collide(shard, vertices, rotation, *box, contact)) {
                        resolve(shard, contact);
                        supported = supported || contact.normal.y > .5f;
                    }
                }
            if (supported) {
                shard.angularVelocity *= std::exp(-5.f * h);
                if (glm::length(shard.velocity) < .10f && glm::length(shard.angularVelocity) < .4f)
                    shard.quietTime += h;
                else shard.quietTime = 0;
                if (shard.quietTime > .35f) {
                    shard.sleeping = true;
                    shard.velocity = shard.angularVelocity = glm::vec3(0);
                }
            } else if (glm::length(shard.velocity) >= .10f || glm::length(shard.angularVelocity) >= .4f) {
                shard.quietTime = 0;
            }
        }
    }
    std::erase_if(m_shards, [](const BallShard &shard) {
        return !shard.sleeping && (shard.position.y < -15.f || shard.age > 8.f);
    });
}

} // namespace pulse
