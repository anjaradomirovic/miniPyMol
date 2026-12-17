#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;
in vec3 vColor;
out vec4 fragColor;

uniform vec3 uLightPosition;
uniform vec3 uCameraPosition;

void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightPosition - vWorldPosition);
    vec3 V = normalize(uCameraPosition - vWorldPosition);
    vec3 H = normalize(L + V);

    float ambient = 0.20;
    float diffuse = max(dot(N, L), 0.0);
    float specular = pow(max(dot(N, H), 0.0), 48.0) * 0.5;

    vec3 color = vColor * (ambient + diffuse) + vec3(specular);
    fragColor = vec4(color, 1.0);
}