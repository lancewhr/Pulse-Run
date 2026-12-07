#version 330 core

in vec3 worldNormal;
in vec3 worldPosition;
out vec4 fragColor;

// These values match LightType in scenedata.h.
const int directionalLight = 1;
const int spotLight = 2;
const int maxLights = 8;

struct Light {
    int type;
    vec3 color;
    vec3 position;
    vec3 direction;
    float intensity;
    float angle;
    float penumbra;
};

uniform Light lights[maxLights];
uniform int lightCount;
uniform float lightScale;
uniform bool distanceFade;
uniform vec3 cameraPosition;
uniform vec3 globalCoefficients;
uniform vec3 ambientColor;
uniform vec3 diffuseColor;
uniform vec3 specularColor;
uniform vec3 emissiveColor;
uniform float shininess;

float spotFalloff(Light light, vec3 toLight) {
    float axisLength = length(light.direction);
    if (axisLength == 0.0 || light.angle <= 0.0) {
        return 0.0;
    }

    // The spot axis points from the light toward the surface.
    float cosine = dot(light.direction / axisLength, -toLight);
    float angle = acos(clamp(cosine, -1.0, 1.0));
    if (angle >= light.angle) {
        return 0.0;
    }

    float innerAngle = light.angle - clamp(light.penumbra, 0.0, light.angle);
    if (angle <= innerAngle) {
        return 1.0;
    }
    return 1.0 - smoothstep(innerAngle, light.angle, angle);
}

void main() {
    vec3 normal = normalize(worldNormal);
    vec3 toCamera = normalize(cameraPosition - worldPosition);
    if (lightScale == 0.0) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    const float inversePi = 0.318309886;
    // Material RGB and light tints are linear. ka represents ambient irradiance
    // in W/m^2; the Lambert and Phong terms convert irradiance to radiance.
    vec3 color = globalCoefficients.x * ambientColor * inversePi;
    vec3 diffuse = globalCoefficients.y * diffuseColor * inversePi;
    float exponent = max(shininess, 0.0);
    vec3 specular = globalCoefficients.z * specularColor * (exponent + 2.0) * (0.5 * inversePi);

    for (int i = 0; i < lightCount; ++i) {
        Light light = lights[i];
        vec3 lightVector = light.type == directionalLight
            ? -light.direction : light.position - worldPosition;
        float distanceToLight = length(lightVector);
        if (distanceToLight == 0.0) {
            continue;
        }
        vec3 toLight = lightVector / distanceToLight;
        float facing = dot(normal, toLight);
        if (facing <= 0.0) {
            continue;
        }

        float falloff = light.type == spotLight ? spotFalloff(light, toLight) : 1.0;
        if (falloff == 0.0 || light.intensity == 0.0) {
            continue;
        }
        if (light.type != directionalLight) {
            // Regularize the point source within 10 cm to avoid a singularity.
            falloff /= max(distanceToLight * distanceToLight, 0.01);
        }

        vec3 reflected = 2.0 * facing * normal - toLight;
        float alignment = clamp(dot(reflected, toCamera), 0.0, 1.0);
        float highlight = alignment > 0.0 ? pow(alignment, exponent) : 0.0;
        color += (light.color * (diffuse + specular * highlight)) * (falloff * facing) * light.intensity;
    }

    float haze = distanceFade ? smoothstep(65.0, 100.0, length(worldPosition - cameraPosition)) : 0.0;
    const vec3 fogColor = vec3(0.15995383, 0.07936339, 0.20264028);
    fragColor = vec4(mix(lightScale * color + emissiveColor, fogColor, haze), 1.0);
}
