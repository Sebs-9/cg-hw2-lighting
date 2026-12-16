#include "scene.hpp"
#include "shaders.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

static_assert(sizeof(Vertex) == 8 * sizeof(float), "Expected packed position, normal and UV");
std::size_t Mesh::indexedBytes() const {
    return vertices.size() * sizeof(Vertex) + indices.size() * sizeof(GLuint);
}
std::size_t Mesh::expandedBytes() const { return indices.size() * sizeof(Vertex); }

Mesh makeSphere(int level) {
    if (level < 0 || level > maxLevel) throw std::invalid_argument("Mesh level out of range");
    Mesh mesh;
    mesh.stacks = 6 << level;
    mesh.sectors = 2 * mesh.stacks;
    auto& vertices = mesh.vertices;
    auto& indices = mesh.indices;
    for (int row = 1; row < mesh.stacks; ++row) {
        const float v = float(row) / mesh.stacks;
        const float theta = glm::pi<float>() * v;
        for (int column = 0; column <= mesh.sectors; ++column) {
            const float u = float(column) / mesh.sectors;
            const float phi = column == mesh.sectors ? 0.0f : glm::two_pi<float>() * u;
            const glm::vec3 p(std::sin(theta) * std::cos(phi), std::cos(theta),
                              std::sin(theta) * std::sin(phi));
            vertices.push_back({p, p, {u, 1.0f - v}});
        }
    }
    const int stride = mesh.sectors + 1;
    for (int row = 0; row < mesh.stacks - 2; ++row) {
        for (int column = 0; column < mesh.sectors; ++column) {
            const GLuint a = row * stride + column;
            const GLuint b = a + 1, c = a + stride, d = c + 1;
            indices.insert(indices.end(), {a, b, c, b, d, c});
        }
    }
    // Each pole wedge needs its own U coordinate. A single pole UV would pull the seam across the cap.
    for (int column = 0; column < mesh.sectors; ++column) {
        const float u = (column + 0.5f) / mesh.sectors;
        const GLuint north = static_cast<GLuint>(vertices.size());
        vertices.push_back({{0, 1, 0}, {0, 1, 0}, {u, 1}});
        vertices.push_back({{0, -1, 0}, {0, -1, 0}, {u, 0}});
        const GLuint top = column, bottom = (mesh.stacks - 2) * stride + column;
        indices.insert(indices.end(), {north, top + 1, top, bottom, bottom + 1, north + 1});
    }
    return mesh;
}

namespace {
GLuint compileShader(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char message[4096]{};
        glGetShaderInfoLog(shader, sizeof(message), nullptr, message);
        glDeleteShader(shader);
        throw std::runtime_error(std::string("Shader compilation failed: ") + message);
    }
    return shader;
}

GLuint makeProgram() {
    const GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment;
    try {
        fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    } catch (...) {
        glDeleteShader(vertex);
        throw;
    }
    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char message[4096]{};
        glGetProgramInfoLog(program, sizeof(message), nullptr, message);
        glDeleteProgram(program);
        throw std::runtime_error(std::string("Shader link failed: ") + message);
    }
    return program;
}

// Periodic longitude keeps both sides of the UV seam identical.
// Plain polar caps keep the ornament from collapsing into a point.
glm::vec3 ceramic(float u, float v) {
    const glm::vec3 glaze(0.06f, 0.39f, 0.46f);
    const glm::vec3 jade(0.16f, 0.62f, 0.63f);
    const glm::vec3 ivory(1.0f, 0.95f, 0.81f);
    const glm::vec3 gold(1.0f, 0.68f, 0.26f);
    const float latitude = std::abs(v - 0.5f);
    if (latitude > 0.40f) return glaze;
    if (latitude > 0.36f) {
        const float d = std::abs(latitude - 0.38f);
        return d < 0.005f || d > 0.016f ? gold : glaze;
    }

    const float y = (v - 0.5f) / 0.144f;
    const float row = std::floor(y + 0.5f);
    const float x = u * 14.0f + 0.5f * row;
    const glm::vec2 local(x - std::floor(x + 0.5f), y - row);
    const float radius = glm::length(local);
    const float angle = std::atan2(local.y, local.x);
    const float petals = 0.30f + 0.10f * std::cos(6.0f * angle);
    if (radius < 0.065f) return gold;
    if (radius < 0.095f) return glaze;
    if (radius < 0.72f * petals) return ivory;
    if (radius < petals) return jade;
    if (radius < petals + 0.026f) return gold;
    if (std::abs(local.x) > 0.43f + std::abs(local.y)) return gold;
    return glaze;
}

GLuint makeTexture() {
    constexpr int width = 1024, height = width / 2;
    constexpr float byteScale = 255.0f / 4;  // Four sub-texel samples per RGB value.
    std::vector<GLubyte> pixels(width * height * 3);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            glm::vec3 color(0.0f);
            for (float j : {0.25f, 0.75f})
                for (float i : {0.25f, 0.75f})
                    color += ceramic((x + i) / width, (y + j) / height);
            for (int c = 0; c < 3; ++c)
                pixels[3 * (y * width + x) + c] = static_cast<GLubyte>(color[c] * byteScale + 0.5f);
        }
    }
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    // OpenGL 2.1 generates the mip chain when level zero is uploaded.
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}
} // namespace

Scene::Scene() {
    program_ = makeProgram();
    texture_ = makeTexture();
    useTexture_ = glGetUniformLocation(program_, "useTexture");
    useReflection_ = glGetUniformLocation(program_, "useReflectionVector");
    glUseProgram(program_);
    glUniform1i(glGetUniformLocation(program_, "surfaceMap"), 0);
    glUseProgram(0);
    glGenBuffers(3, buffers_);
}

Scene::~Scene() {
    glDeleteBuffers(3, buffers_);
    glDeleteTextures(1, &texture_);
    glDeleteProgram(program_);
}

void Scene::setLevel(int level) {
    if (level_ == level) return;
    mesh_ = makeSphere(level);
    std::vector<Vertex> flat;
    flat.reserve(mesh_.indices.size());
    for (GLuint index : mesh_.indices) flat.push_back(mesh_.vertices[index]);
    glBindBuffer(GL_ARRAY_BUFFER, buffers_[0]);
    glBufferData(GL_ARRAY_BUFFER, mesh_.vertices.size() * sizeof(Vertex), mesh_.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers_[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh_.indices.size() * sizeof(GLuint), mesh_.indices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, buffers_[2]);
    glBufferData(GL_ARRAY_BUFFER, flat.size() * sizeof(Vertex), flat.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    level_ = level;
}

void Scene::submit(Submission submission) const {
    const GLsizei count = static_cast<GLsizei>(mesh_.indices.size());
    if (submission == Submission::Immediate) {
        glBegin(GL_TRIANGLES);
        for (GLuint index : mesh_.indices) {
            const Vertex& vertex = mesh_.vertices[index];
            glNormal3fv(glm::value_ptr(vertex.normal));
            glTexCoord2fv(glm::value_ptr(vertex.uv));
            glVertex3fv(glm::value_ptr(vertex.position));
        }
        glEnd();
        return;
    }
    const bool indexed = submission == Submission::Indexed;
    glBindBuffer(GL_ARRAY_BUFFER, buffers_[indexed ? 0 : 2]);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, position)));
    glNormalPointer(GL_FLOAT, sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, normal)));
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, uv)));
    if (indexed) {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers_[1]);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    } else {
        glDrawArrays(GL_TRIANGLES, 0, count);
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Scene::draw(const Settings& s, bool phong, Viewport vp) const {
    glViewport(vp.x, vp.y, vp.width, vp.height);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vp.x, vp.y, vp.width, vp.height);
    glClearColor(0.071f, 0.094f, 0.122f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_COLOR_MATERIAL);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glShadeModel(GL_SMOOTH);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);
    glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR);
    const GLfloat zero[] = {0, 0, 0, 1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, zero);
    // Leave headroom for the specular peak so that interpolation remains visible.
    const GLfloat ambient[] = {0.18f, 0.20f, 0.25f, 1};
    const GLfloat diffuse[] = {0.77f, 0.77f, 0.77f, 1};
    const GLfloat specular[] = {0.61f, 0.61f, 0.61f, 1};
    const GLfloat coating[] = {0.84f, 0.45f, 0.285f, 1};
    const GLfloat gloss[] = {0.31f, 0.84f, 1.0f, 1};
    // Raise the wireframe shadow floor so thin edges stay visible on the dark background.
    const GLfloat wireAmbient[] = {0.36f, 0.45f, 0.56f, 1};
    const auto baseLight = s.wireframe ? wireAmbient : ambient;
    glLightfv(GL_LIGHT0, GL_AMBIENT, s.ambient ? baseLight : zero);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, s.diffuse ? diffuse : zero);
    glLightfv(GL_LIGHT0, GL_SPECULAR, s.specular ? specular : zero);
    // A neutral base preserves the texture palette on both lighting paths.
    const GLfloat porcelain[] = {0.80f, 0.80f, 0.80f, 1};
    glMaterialfv(GL_FRONT, GL_AMBIENT_AND_DIFFUSE, s.textured ? porcelain : coating);
    const GLfloat glazeGloss[] = {0.39f, 0.39f, 0.39f, 1};
    glMaterialfv(GL_FRONT, GL_SPECULAR, s.textured ? glazeGloss : gloss);
    glMaterialf(GL_FRONT, GL_SHININESS, s.shininess);

    const float aspect = float(vp.width) / vp.height;
    const float fov = 2.0f * std::atan(0.37f * std::max(1.0f, 1.0f / aspect));
    const glm::mat4 projection = glm::perspective(fov, aspect, 0.1f, 20.0f);
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(glm::value_ptr(projection));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    constexpr float cameraDistance = 3.5f, lightOrbit = 3.2f;
    const float az = glm::radians(s.lightAngle);
    const glm::vec4 light(lightOrbit * std::sin(az), 1.6f, -cameraDistance + lightOrbit * std::cos(az), 1);
    glLightfv(GL_LIGHT0, GL_POSITION, glm::value_ptr(light));
    glm::mat4 modelView = glm::translate(glm::mat4(1), glm::vec3(0, 0, -cameraDistance));
    modelView = glm::rotate(modelView, glm::radians(13.0f), glm::vec3(1, 0, 0));
    modelView = glm::rotate(modelView, glm::radians(s.rotation), glm::vec3(0, 1, 0));
    glLoadMatrixf(glm::value_ptr(modelView));

    glActiveTexture(GL_TEXTURE0);
    glClientActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s.textured ? texture_ : 0);
    if (s.textured) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glUseProgram(phong ? program_ : 0);
    if (phong) {
        glUniform1i(useTexture_, s.textured);
        glUniform1i(useReflection_, s.reflectionVector);
    }
    glPolygonMode(GL_FRONT_AND_BACK, s.wireframe ? GL_LINE : GL_FILL);
    submit(s.submission);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
}
