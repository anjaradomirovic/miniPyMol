#version 330 core

layout (location = 0) in vec3 aPosition;   // po temenu (iz mesh-a sfere)
layout (location = 1) in vec3 aNormal;     // po temenu
layout (location = 2) in mat4 aModel;      // po INSTANCI (zauzima lokacije 2, 3, 4, 5)
layout (location = 6) in vec3 aColor;      // po INSTANCI

uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vWorldPosition;
out vec3 vNormal;
out vec3 vColor;

void main() {
    vec4 world = aModel * vec4(aPosition, 1.0);
    vWorldPosition = world.xyz;
    // Normal matrica po instanci: transpose(inverse(mat3(model))).
    vNormal = transpose(inverse(mat3(aModel))) * aNormal;
    vColor = aColor;
    gl_Position = uProjection * uView * world;
}