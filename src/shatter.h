#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "physics.h"
#include <vector>

namespace pulse {

struct ShardVertex {
    glm::vec3 position, normal;
};

struct BallShard {
    glm::vec3 position{0}, velocity{0}, angularVelocity{0};
    glm::quat orientation{1, 0, 0, 0};
    float age = 0, quietTime = 0, radius = 0, inverseInertia = 0;
    bool sleeping = false;
    std::vector<ShardVertex> shell, interior;
    std::vector<glm::vec3> collisionVertices, collisionNormals, collisionEdges;
};

class ShatterSystem {
  public:
    void reset();
    void breakSphere(glm::vec3 center, float radius, glm::vec3 impactNormal, std::uint32_t seed);
    void update(float dt, const std::vector<Box> &terrain = {});
    bool shattered() const { return m_shattered; }
    const std::vector<BallShard> &shards() const { return m_shards; }

  private:
    bool m_shattered = false;
    std::vector<BallShard> m_shards;
};

} // namespace pulse
