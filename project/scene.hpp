#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <cstddef>
#include <vector>

inline constexpr int maxLevel = 4;

enum class Submission { Indexed, Expanded, Immediate };

// Angles are in degrees. The reflection-vector switch affects only the fragment path.
struct Settings {
    int level = 2;
    Submission submission = Submission::Indexed;
    float lightAngle = -33.0f;
    float shininess = 80.0f;
    float rotation = 12.0f;
    bool ambient = true;
    bool diffuse = true;
    bool specular = true;
    bool reflectionVector = false;
    bool wireframe = false;
    bool textured = false;
};

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<GLuint> indices;
    int stacks = 0;
    int sectors = 0;
    std::size_t triangleCount() const { return indices.size() / 3; }
    // GPU payload per path, excluding driver overhead and other resident buffers.
    std::size_t indexedBytes() const;
    std::size_t expandedBytes() const;
};

// Build an outward-wound UV sphere for levels 0 through maxLevel. No GL context required.
Mesh makeSphere(int level);

// OpenGL viewport coordinates, measured in framebuffer pixels from the bottom left.
struct Viewport { int x, y, width, height; };

// Owns GL objects. Construct and destroy while their compatibility context is current.
class Scene {
public:
    Scene();
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // Refresh both VBO layouts only when the mesh resolution changes.
    void setLevel(int level);
    const Mesh& mesh() const { return mesh_; }
    // Draw the selected mesh into a nonempty viewport. Call setLevel first.
    // phong=false selects fixed-function Gouraud, true selects the fragment shader.
    void draw(const Settings& settings, bool phong, Viewport viewport) const;

private:
    Mesh mesh_;
    int level_ = -1;
    GLuint program_ = 0;
    GLuint texture_ = 0;
    GLuint buffers_[3]{};
    GLint useTexture_ = -1;
    GLint useReflection_ = -1;
    // All paths consume the same triangle order and position/normal/UV triples.
    void submit(Submission submission) const;
};
