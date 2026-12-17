#pragma once
#include "scene.hpp"
#include <array>
#include <filesystem>
#include <iterator>
#include <vector>

// The UI, capture path, CSV writer and self-test share one experiment setup.
inline constexpr int repetitions = 8;
inline constexpr int sampleRounds = 11;
inline constexpr Viewport testViewport{0, 0, 512, 512};
inline constexpr std::array<int, 2> benchmarkLevels{1, maxLevel};

struct Variant {
    const char* key;
    const char* zh;
    const char* en;
    Submission path;
    bool phong;
    bool textured;
};

inline constexpr Variant variants[] = {
    {"indexed_phong", "索引 VBO · Phong", "Indexed VBO / Phong", Submission::Indexed, true, false},
    {"expanded_phong", "展开 VBO · Phong", "Expanded VBO / Phong", Submission::Expanded, true, false},
    {"immediate_phong", "glVertex · Phong", "glVertex / Phong", Submission::Immediate, true, false},
    {"indexed_phong_texture", "索引 VBO · Phong 纹理", "Indexed VBO / textured Phong", Submission::Indexed, true, true},
    {"indexed_gouraud", "索引 VBO · Gouraud", "Indexed VBO / Gouraud", Submission::Indexed, false, false}
};
inline constexpr auto variantCount = std::size(variants);

// Medians per sphere. Completion includes glFinish. The quartiles refer to completion.
struct Measurement {
    int level;
    int triangles;
    std::size_t variant;
    double submitMs;
    double completeMs;
    double lowerQuartileMs;
    double upperQuartileMs;
};

// Draw into testViewport in the current back buffer. Rows follow benchmarkLevels,
// then variants. Restore the displayed mesh and clear the buffer before rendering the UI.
std::vector<Measurement> measure(Scene& scene);

// Save the timings and sample counts. Throws when the target cannot be written.
void writeMeasurements(const std::filesystem::path& path, const std::vector<Measurement>& rows);

// Requires a back buffer large enough for testViewport. The checks change the
// active mesh and overwrite the viewport. A failed invariant throws an exception.
void checkScene(Scene& scene);
