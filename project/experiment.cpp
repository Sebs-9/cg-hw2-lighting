#include "experiment.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
constexpr int minCoverage = testViewport.width * testViewport.height / 4;
constexpr int channelThreshold = 12;
using Clock = std::chrono::steady_clock;
using Samples = std::array<double, sampleRounds>;

// Linear interpolation between adjacent ranks for the 0.25, 0.5 and 0.75 quantiles.
double quantile(const Samples& sorted, double fraction) {
    const double rank = (sorted.size() - 1) * fraction;
    const auto lower = static_cast<std::size_t>(rank);
    const auto upper = static_cast<std::size_t>(std::ceil(rank));
    return sorted[lower] + (sorted[upper] - sorted[lower]) * (rank - lower);
}

Settings forVariant(int level, const Variant& variant) {
    Settings s;
    s.level = level;
    s.submission = variant.path;
    s.textured = variant.textured;
    return s;
}

void require(bool truth, const char* description) {
    if (!truth) throw std::runtime_error(description);
}

std::vector<unsigned char> readImage(Scene& scene, const Settings& s, bool phong) {
    scene.setLevel(s.level);
    scene.draw(s, phong, testViewport);
    std::vector<unsigned char> pixels(testViewport.width * testViewport.height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(testViewport.x, testViewport.y, testViewport.width, testViewport.height,
                 GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    require(glGetError() == GL_NO_ERROR, "OpenGL error while drawing or reading pixels");
    return pixels;
}

struct Difference {
    int foreground = 0, aboveThreshold = 0, maxChannel = 0;
    double mean = 0.0;
};

// Both frames have the same clear colour at the bottom left. Use the union of
// covered pixels so differences on the silhouette are included in the mean.
Difference compare(const std::vector<unsigned char>& a, const std::vector<unsigned char>& b) {
    require(!a.empty() && a.size() == b.size() && a.size() % 3 == 0, "Mismatched RGB images");
    Difference d;
    for (std::size_t i = 0; i < a.size(); i += 3) {
        bool foreground = false;
        int maximum = 0, sum = 0;
        for (int c = 0; c < 3; ++c) {
            const int delta = std::abs(int(a[i + c]) - b[i + c]);
            maximum = std::max(maximum, delta);
            sum += delta;
            foreground |= a[i + c] != a[c] || b[i + c] != b[c];
        }
        d.maxChannel = std::max(d.maxChannel, maximum);
        if (foreground) {
            ++d.foreground;
            d.aboveThreshold += maximum >= channelThreshold;
            d.mean += sum;
        }
    }
    if (d.foreground) d.mean /= 3.0 * d.foreground;
    return d;
}
} // namespace

std::vector<Measurement> measure(Scene& scene) {
    using Milliseconds = std::chrono::duration<double, std::milli>;
    std::vector<Measurement> rows;
    for (int level : benchmarkLevels) {
        scene.setLevel(level);
        std::array<Samples, variantCount> submit{}, complete{};
        for (std::size_t variant = 0; variant < variantCount; ++variant) {
            const auto settings = forVariant(level, variants[variant]);
            for (int i = 0; i < repetitions; ++i) scene.draw(settings, variants[variant].phong, testViewport);
        }
        glFinish();
        // Rotate the starting case to spread clock variation across the five paths.
        for (int round = 0; round < sampleRounds; ++round) {
            for (std::size_t slot = 0; slot < variantCount; ++slot) {
                const auto variant = (round + slot) % variantCount;
                const auto settings = forVariant(level, variants[variant]);
                glFinish();
                const auto begin = Clock::now();
                for (int i = 0; i < repetitions; ++i) scene.draw(settings, variants[variant].phong, testViewport);
                const auto submitted = Clock::now();
                glFinish();
                const auto finished = Clock::now();
                submit[variant][round] = Milliseconds(submitted - begin).count() / repetitions;
                complete[variant][round] = Milliseconds(finished - begin).count() / repetitions;
            }
        }
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL error during benchmark");
        for (std::size_t variant = 0; variant < variantCount; ++variant) {
            std::sort(submit[variant].begin(), submit[variant].end());
            std::sort(complete[variant].begin(), complete[variant].end());
            const auto& times = complete[variant];
            rows.push_back({level, static_cast<int>(scene.mesh().triangleCount()), variant,
                            quantile(submit[variant], 0.5), quantile(times, 0.5),
                            quantile(times, 0.25), quantile(times, 0.75)});
        }
    }
    return rows;
}

void writeMeasurements(const std::filesystem::path& path, const std::vector<Measurement>& rows) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("Cannot create benchmark CSV");
    out << "level,triangles,variant,submit_ms,complete_ms,complete_q1_ms,complete_q3_ms,rounds,draws_per_round\n";
    out << std::fixed << std::setprecision(6);
    for (const auto& row : rows) {
        out << row.level << ',' << row.triangles << ',' << variants[row.variant].key << ','
            << row.submitMs << ',' << row.completeMs << ',' << row.lowerQuartileMs << ','
            << row.upperQuartileMs << ',' << sampleRounds << ',' << repetitions << '\n';
    }
    out.close();
    if (!out) throw std::runtime_error("Cannot write benchmark CSV");
}

static void checkGeometry() {
    for (int level = 0; level <= maxLevel; ++level) {
        const auto mesh = makeSphere(level);
        const auto triangles = 2 * mesh.sectors * (mesh.stacks - 1);
        const auto vertices = (mesh.sectors + 1) * (mesh.stacks - 1) + 2 * mesh.sectors;
        require(mesh.indices.size() == 3u * triangles && mesh.vertices.size() == vertices, "Incorrect mesh counts");
        for (const auto& vertex : mesh.vertices) {
            require(std::abs(glm::length(vertex.normal) - 1.0f) < 2e-5f, "Normal is not a unit vector");
        }
        for (int row = 0; row < mesh.stacks - 1; ++row) {
            const int start = row * (mesh.sectors + 1);
            const auto& first = mesh.vertices.at(start);
            const auto& last = mesh.vertices.at(start + mesh.sectors);
            require(first.position == last.position && first.normal == last.normal &&
                    first.uv.x == 0.0f && last.uv.x == 1.0f && first.uv.y == last.uv.y,
                    "Longitude seam is not closed or has incorrect UVs");
        }
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            const auto& a = mesh.vertices.at(mesh.indices[i]);
            const auto& b = mesh.vertices.at(mesh.indices[i + 1]);
            const auto& c = mesh.vertices.at(mesh.indices[i + 2]);
            require(glm::dot(glm::cross(b.position - a.position, c.position - a.position), a.normal) > 0,
                    "Degenerate or inward triangle");
            const auto span = std::max({a.uv.x, b.uv.x, c.uv.x}) - std::min({a.uv.x, b.uv.x, c.uv.x});
            require(span <= 1.0f / mesh.sectors + 1e-6f, "Triangle crosses the texture seam");
        }
        std::cout << "L" << level << " vertices=" << mesh.vertices.size() << " triangles=" << triangles
                  << " indexed_bytes=" << mesh.indexedBytes() << " expanded_bytes=" << mesh.expandedBytes() << '\n';
    }
}

// Compare the three submission paths independently of shading and texture choice.
static void checkDrawPaths(Scene& scene) {
    Settings s;
    for (int level = 0; level <= maxLevel; ++level) {
        s.level = level;
        for (bool phong : {false, true}) {
            for (bool texture : {false, true}) {
                s.textured = texture;
                s.submission = Submission::Indexed;
                const auto indexed = readImage(scene, s, phong);
                for (auto path : {Submission::Expanded, Submission::Immediate}) {
                    s.submission = path;
                    const auto delta = compare(indexed, readImage(scene, s, phong));
                    require(delta.foreground > minCoverage && delta.mean < 0.25 && delta.aboveThreshold < 30,
                            "Submission paths disagree or sphere is missing");
                    std::cout << "Equivalent L" << level << " shading=" << (phong ? "Phong" : "Gouraud")
                              << " texture=" << texture << " path=" << (path == Submission::Expanded ? "expanded" : "immediate")
                              << " mean_abs_rgb=" << delta.mean << " max_channel=" << delta.maxChannel << '\n';
                }
            }
        }
    }
}

static void checkConvergence(Scene& scene) {
    Settings s;
    double coarseError = 0.0;
    for (int level = 0; level <= maxLevel; ++level) {
        s.level = level;
        const auto delta = compare(readImage(scene, s, false), readImage(scene, s, true));
        require(delta.foreground > minCoverage, "Missing lit sphere");
        if (level == 0) {
            require(delta.aboveThreshold > 1000, "Coarse Gouraud and Phong unexpectedly agree");
            coarseError = delta.mean;
        }
        if (level == maxLevel)
            require(delta.mean < coarseError * 0.25, "Refining the mesh did not reduce shading error");
        std::cout << "Shading comparison L" << level << " foreground=" << delta.foreground
                  << " mean_abs_rgb=" << delta.mean << " max_channel=" << delta.maxChannel
                  << " pixels_ge" << channelThreshold << "=" << delta.aboveThreshold
                  << " pct_delta_ge" << channelThreshold << "=" << 100.0 * delta.aboveThreshold / delta.foreground << '\n';
    }
}

static void checkLighting(Scene& scene) {
    Settings s;
    s.diffuse = s.specular = false;
    require(compare(readImage(scene, s, false), readImage(scene, s, true)).mean < 1.0,
            "Ambient-only calibration differs between lighting paths");
    auto ambientOnly = readImage(scene, s, true);
    s.diffuse = true;
    auto matte = readImage(scene, s, true);
    require(compare(ambientOnly, matte).mean > 10, "Diffuse term has no effect");
    s.specular = true;
    auto full = readImage(scene, s, true);
    require(compare(matte, full).aboveThreshold > 400, "Specular term has no effect");
    s.ambient = false;
    require(compare(readImage(scene, s, true), full).mean > 5, "Ambient term has no effect");
    s.ambient = true;
    s.reflectionVector = true;
    require(compare(full, readImage(scene, s, true)).aboveThreshold > 250, "Specular model has no effect");
    s.reflectionVector = false;
    s.textured = true;
    require(compare(full, readImage(scene, s, true)).mean > 5, "Texture mapping has no effect");
    s.textured = false;
    s.wireframe = true;
    require(compare(full, readImage(scene, s, true)).aboveThreshold > 1000, "Wireframe has no effect");
}

void checkScene(Scene& scene) {
    checkGeometry();
    checkDrawPaths(scene);
    checkConvergence(scene);
    checkLighting(scene);
    std::cout << "Self-check passed: geometry, winding, normals, UV seams, lighting, draw paths and texture.\n";
}
