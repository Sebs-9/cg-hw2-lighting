#pragma once

// Interpolate positions and normals in eye space. Normalize the normal after interpolation.
inline constexpr char vertexSource[] = R"GLSL(#version 120
varying vec3 eyePosition;
varying vec3 eyeNormal;
varying vec2 surfaceUV;

void main() {
    eyePosition = (gl_ModelViewMatrix * gl_Vertex).xyz;
    eyeNormal = gl_NormalMatrix * gl_Normal;
    surfaceUV = gl_MultiTexCoord0.st;
    gl_Position = ftransform();
}
)GLSL";

// Scene::draw provides the eye-space point light (GL_LIGHT0) and front material.
// The default half vector matches fixed-function Gouraud. The optional reflection
// vector changes only the specular term. When enabled, surfaceMap uses texture unit 0.
inline constexpr char fragmentSource[] = R"GLSL(#version 120
varying vec3 eyePosition;
varying vec3 eyeNormal;
varying vec2 surfaceUV;
uniform bool useTexture;
uniform bool useReflectionVector;
uniform sampler2D surfaceMap;

void main() {
    vec3 N = normalize(eyeNormal);
    vec3 L = normalize(gl_LightSource[0].position.xyz - eyePosition);
    vec3 V = normalize(-eyePosition);
    float diffuseFactor = max(dot(N, L), 0.0);
    float specularFactor = 0.0;
    if (diffuseFactor > 0.0) {
        float alignment = useReflectionVector
            ? dot(reflect(-L, N), V)
            : dot(N, normalize(L + V));
        specularFactor = pow(max(alignment, 0.0), gl_FrontMaterial.shininess);
    }
    vec3 ambient = gl_FrontLightProduct[0].ambient.rgb;
    vec3 diffuse = gl_FrontLightProduct[0].diffuse.rgb * diffuseFactor;
    vec3 specular = gl_FrontLightProduct[0].specular.rgb * specularFactor;
    // Match GL_SEPARATE_SPECULAR_COLOR: the glaze reflects light above the pigment.
    vec3 color = clamp(ambient + diffuse, 0.0, 1.0);
    if (useTexture)
        color *= texture2D(surfaceMap, surfaceUV).rgb;
    gl_FragColor = vec4(clamp(color + specular, 0.0, 1.0), 1.0);
}
)GLSL";
