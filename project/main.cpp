#include "experiment.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

#include <algorithm>
#include <iterator>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
constexpr int captureWidth = 1280, captureHeight = 720, fps = 24;
constexpr float rotationSpeed = 26.0f, fullTurn = 360.0f, titleSize = 32.0f;
namespace demo {
constexpr int terms = 6, wire = 12, sweep = 16, secondsPerLevel = 2;
constexpr int reflection = sweep + secondsPerLevel * (maxLevel + 1);
constexpr int paths = reflection + 4, texture = paths + 6, timing = texture + 6, duration = timing + 5;
}
constexpr float rail = 250.0f, gutter = 19.0f;
constexpr float bodySize = 17.0f;
constexpr ImVec4 accentColor{0.53f, 0.84f, 0.80f, 1};
constexpr ImGuiWindowFlags fixedWindow = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
    ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse;
bool chinese = false;
ImFont* displayFont = nullptr;
const char* tr(const char* zh, const char* en) { return chinese ? zh : en; }

// Call after ImGui::CreateContext. Use English labels if the Chinese font cannot be loaded.
void configureUi() {
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    fs::path fontDir;
#ifdef _WIN32
    wchar_t windowsDir[MAX_PATH + 1]{};
    const UINT length = GetWindowsDirectoryW(windowsDir, MAX_PATH + 1);
    if (length && length <= MAX_PATH) fontDir = fs::path(windowsDir) / "Fonts";
#endif
    const auto chineseFont = fontDir / "msyh.ttc";
    static ImVector<ImWchar> ranges;
    if (!fontDir.empty() && fs::is_regular_file(chineseFont)) {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
        builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        builder.AddText("渲染逐顶点片元着色漫反射镜面高光半程向量高光指数旋转球体网格经纬细分索引缓冲展开耗时三角形端点棱轮廓贴图框显存纹理校准绘制预热四分位估算粗糙弧插值法线缓存采样着色器极缝微秒毫秒区间轨迹单帧路径经纬纹样接缝·×–°");
        builder.BuildRanges(&ranges);
        chinese = io.Fonts->AddFontFromFileTTF(chineseFont.u8string().c_str(), bodySize, nullptr, ranges.Data) != nullptr;
    }
    if (!chinese) {
        ImFontConfig basic;
        basic.SizePixels = bodySize;
        io.Fonts->AddFontDefault(&basic);
    }
    const auto display = fontDir / "segoeuib.ttf";
    if (!fontDir.empty() && fs::is_regular_file(display)) displayFont = io.Fonts->AddFontFromFileTTF(display.u8string().c_str(), titleSize);
    if (!displayFont) displayFont = io.Fonts->Fonts[0];
    auto& style = ImGui::GetStyle();
    style.WindowRounding = 0;
    style.WindowBorderSize = 0;
    style.FrameRounding = 4;
    style.GrabRounding = 3;
    style.WindowPadding = ImVec2(16, 16);
    style.ItemSpacing = ImVec2(8, 6);
    style.FramePadding = ImVec2(7, 4);
    auto* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.085f, 0.113f, 0.145f, 1);
    colors[ImGuiCol_Text] = ImVec4(0.92f, 0.94f, 0.95f, 1);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.64f, 0.71f, 0.75f, 1);
    colors[ImGuiCol_FrameBg] = ImVec4(0.14f, 0.19f, 0.23f, 1);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.20f, 0.28f, 0.32f, 1);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.24f, 0.35f, 0.39f, 1);
    colors[ImGuiCol_CheckMark] = ImVec4(0.40f, 0.82f, 0.78f, 1);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.13f, 0.39f, 0.40f, 1);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.14f, 0.44f, 0.45f, 1);
    colors[ImGuiCol_Button] = ImVec4(0.15f, 0.33f, 0.35f, 1);
    colors[ImGuiCol_ButtonHovered] = colors[ImGuiCol_HeaderHovered] = ImVec4(0.22f, 0.43f, 0.45f, 1);
    colors[ImGuiCol_Header] = ImVec4(0.17f, 0.34f, 0.36f, 1);
}

struct UiState {
    Settings settings;
    bool rotate = false;
    bool timings = false;
    std::vector<Measurement> rows;
    const char* caption = nullptr;
};

void section(const char* name) {
    ImGui::Spacing();
    ImGui::TextColored(accentColor, "%s", name);
    ImGui::Separator();
}

// Update the mesh before displaying its counts. The timing button also draws
// benchmark frames and leaves the last measured mesh active.
void panel(UiState& ui, Scene& scene, float height) {
    auto& s = ui.settings;
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({rail, height});
    ImGui::Begin("Parameters", nullptr, fixedWindow);
    ImGui::TextUnformatted(tr("光照与绘制", "Shading and geometry"));
    section(tr("球体网格", "Sphere mesh"));
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderInt("##level", &s.level, 0, maxLevel, tr("细分级别  L%d", "Mesh level  L%d"), ImGuiSliderFlags_AlwaysClamp);
    scene.setLevel(s.level);
    ImGui::TextDisabled("%d × %d   /   %zu %s", scene.mesh().stacks, scene.mesh().sectors,
                        scene.mesh().triangleCount(), tr("个三角形", "triangles"));
    ImGui::Checkbox(tr("显示线框", "Wireframe"), &s.wireframe);
    ImGui::SameLine();
    ImGui::Checkbox(tr("纹理贴图", "Texture"), &s.textured);

    section(tr("提交方式", "Draw path"));
    const char* paths[] = {tr("索引 VBO", "Indexed VBO"), tr("展开 VBO", "Expanded VBO"), "glVertex"};
    int path = static_cast<int>(s.submission);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##submission", &path, paths, IM_ARRAYSIZE(paths))) s.submission = static_cast<Submission>(path);
    const auto& mesh = scene.mesh();
    if (s.submission == Submission::Immediate)
        ImGui::TextDisabled("%zu %s", mesh.indices.size(), tr("次 glVertex 调用", "glVertex calls"));
    else {
        const bool indexed = s.submission == Submission::Indexed;
        ImGui::TextDisabled("%zu %s   /   %.1f KiB",
            indexed ? mesh.vertices.size() : mesh.indices.size(), tr("个顶点", "vertices"),
            (indexed ? mesh.indexedBytes() : mesh.expandedBytes()) / 1024.0);
    }

    section(tr("光照分量", "Lighting terms"));
    ImGui::Checkbox(tr("环境", "Amb."), &s.ambient);
    ImGui::SameLine();
    ImGui::Checkbox(tr("漫反射", "Diff."), &s.diffuse);
    ImGui::SameLine();
    ImGui::Checkbox(tr("高光", "Spec."), &s.specular);
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##light", &s.lightAngle, -130, 130, tr("光源方位  %.0f°", "Light azimuth  %.0f°"), ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##shiny", &s.shininess, 2, 128, tr("高光指数  %.0f", "Shininess  %.0f"), ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox(tr("Phong 使用反射向量", "Reflection vector (Phong)"), &s.reflectionVector);

    section(tr("观察角度", "Viewing angle"));
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##angle", &s.rotation, 0, fullTurn, tr("球体转角  %.0f°", "Rotation  %.0f°"), ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox(tr("自动旋转", "Auto-rotate"), &ui.rotate);
    ImGui::Spacing();
    if (ImGui::Button(ui.timings ? tr("返回球体对照", "Back to spheres") : tr("测量绘制耗时", "Measure draw times"), {-1, 34})) {
        if (!ui.timings) ui.rows = measure(scene);
        ui.timings = !ui.timings;
    }
    ImGui::End();
}

// Display the same ordered conditions and sample counts as the exported CSV.
void timingTable(const UiState& ui, float width, float height) {
    ImGui::SetNextWindowPos({rail + gutter, 20});
    ImGui::SetNextWindowSize({width - rail - 2 * gutter, height - 109});
    ImGui::Begin("Timing", nullptr, fixedWindow);
    ImGui::TextColored(accentColor, "%s", tr("绘制耗时", "Draw times"));
    ImGui::Spacing();
    const auto& low = ui.rows.at(0);
    const auto& high = ui.rows.at(variantCount);
    ImGui::TextWrapped(tr("%d × %d 单球视口，每轮绘制 %d 次，取 %d 轮中位数。",
                          "%d × %d viewport, %d draws per round, median of %d rounds."),
                       testViewport.width, testViewport.height, repetitions, sampleRounds);
    ImGui::TextDisabled(tr("L%d 为 %d 个三角形，L%d 为 %d 个三角形。", "L%d uses %d triangles, L%d uses %d."),
                        low.level, low.triangles, high.level, high.triangles);
    ImGui::Spacing();
    const float tableWidth = ImGui::GetContentRegionAvail().x;
    if (ImGui::BeginTable("Results", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingFixedFit, {tableWidth, 0})) {
        ImGui::TableSetupColumn(tr("绘制方式", "Path"), ImGuiTableColumnFlags_WidthFixed, tableWidth * 0.34f);
        const std::string lowLabel = "L" + std::to_string(low.level);
        const std::string highLabel = "L" + std::to_string(high.level);
        const auto total = tr(" 完成 / ms", " total / ms");
        const auto submit = tr(" 提交 / ms", " submit / ms");
        ImGui::TableSetupColumn((lowLabel + total).c_str(), ImGuiTableColumnFlags_WidthFixed, tableWidth * 0.20f);
        ImGui::TableSetupColumn((highLabel + submit).c_str(), ImGuiTableColumnFlags_WidthFixed, tableWidth * 0.20f);
        ImGui::TableSetupColumn((highLabel + total).c_str(), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (std::size_t i = 0; i < variantCount; ++i) {
            ImGui::TableNextRow(0, 40);
            ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(tr(variants[i].zh, variants[i].en));
            ImGui::TableSetColumnIndex(1); ImGui::Text("%.4f", ui.rows[i].completeMs);
            ImGui::TableSetColumnIndex(2); ImGui::Text("%.4f", ui.rows[variantCount + i].submitMs);
            ImGui::TableSetColumnIndex(3); ImGui::Text("%.4f", ui.rows[variantCount + i].completeMs);
        }
        ImGui::EndTable();
    }
    ImGui::Spacing();
    ImGui::TextWrapped("%s", tr("提交计时到最后一次绘制调用返回。完成计时继续等到 glFinish 返回。", "Submit stops when draw calls return. Total includes the final glFinish wait."));
    ImGui::TextDisabled("%s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    ImGui::End();
}

// Both lanes use the current framebuffer scale and share the same scene state.
void frame(GLFWwindow* window, UiState& ui, Scene& scene) {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    const auto size = ImGui::GetIO().DisplaySize;
    int fbw, fbh;
    glfwGetFramebufferSize(window, &fbw, &fbh);
    if (fbw == 0 || fbh == 0 || size.x <= rail || size.y <= 0) { ImGui::EndFrame(); return; }
    const float sx = fbw / size.x, sy = fbh / size.y;
    // Clear after measurement so the last test sphere cannot show through the UI.
    panel(ui, scene, size.y);
    glViewport(0, 0, fbw, fbh);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.053f, 0.071f, 0.094f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // Restore the displayed mesh after a benchmark.
    scene.setLevel(ui.settings.level);
    auto* ink = ImGui::GetBackgroundDrawList();
    const char* caption = ui.caption;
    if (ui.timings) {
        timingTable(ui, size.x, size.y);
        caption = tr("同一视口测量五种绘制条件，表中给出每次绘制的毫秒数。", "Measured milliseconds per draw under five controlled conditions.");
    } else {
        if (!caption) caption = tr("两侧共用同一网格、材质、光源和观察角度。", "Both views share geometry, material, light and camera.");
        const float card = std::floor((size.x - rail - 3 * gutter) / 2);
        const float top = 91, bottom = size.y - 78;
        for (int lane = 0; lane < 2; ++lane) {
            const float x = rail + gutter + lane * (card + gutter);
            const float edge = x + card;
            Viewport vp{int(std::round(x * sx)), int(std::round((size.y - bottom) * sy)),
                        std::max(1, int(std::round(card * sx))), std::max(1, int(std::round((bottom - top) * sy)))};
            scene.draw(ui.settings, lane == 1, vp);
            ink->AddText(displayFont, titleSize, {x, 13}, IM_COL32(235, 241, 240, 255), lane ? "Phong" : "Gouraud");
            const char* model = ui.settings.reflectionVector ? tr("逐片元 · GLSL · 反射向量", "Per fragment / GLSL / reflection vector")
                                                             : tr("逐片元 · GLSL · 半程向量", "Per fragment / GLSL / half vector");
            ink->AddText({x + 1, 58}, IM_COL32(162, 189, 197, 255),
                         lane ? model : tr("逐顶点 · OpenGL 固定管线", "Per vertex / fixed-function OpenGL"));
            ink->AddRect({x - 1, top - 1}, {edge + 1, bottom + 1}, IM_COL32(58, 76, 88, 255));
        }
    }
    ink->AddLine({rail, 0}, {rail, size.y}, IM_COL32(55, 73, 85, 255));
    ink->AddText({rail + gutter, size.y - 52}, IM_COL32(202, 221, 221, 255), caption);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

// Sample by video time in seconds, independently of real-time rendering speed.
void demoState(UiState& ui, float t) {
    ui.settings = Settings{};
    auto& s = ui.settings;
    ui.caption = nullptr;
    ui.timings = false;
    ui.rotate = false;
    if (t < demo::terms) {
        s.level = t < 2 ? 2 : 0;
        s.lightAngle = -78.0f + 15.0f * t;
        ui.caption = tr("移动光源，观察高光经过三角形内部时的形状。", "Move the light and follow the highlight across a triangle.");
    } else if (t < demo::wire) {
        s.diffuse = t >= demo::terms + 2;
        s.specular = t >= demo::terms + 4;
        ui.caption = !s.diffuse ? tr("仅环境光，表面的明暗一致。", "Ambient light alone.") :
                     !s.specular ? tr("加入漫反射，朝向光源的表面变亮。", "Add diffuse light to reveal surface orientation.") :
                              tr("加入镜面反射，球面上出现局部亮斑。", "Add the view-dependent specular highlight.");
    } else if (t < demo::sweep) {
        s.level = t < demo::wire + 2 ? 1 : 3;
        s.wireframe = true;
        ui.caption = tr("观察三角形的连接。每次细分都将经纬两个方向的段数加倍。", "Inspect the triangles. Each level doubles both angular resolutions.");
    } else if (t < demo::reflection) {
        s.level = static_cast<int>((t - demo::sweep) / demo::secondsPerLevel);
        ui.caption = tr("固定光源、材质和视角，从 L0 到 L4 比较高光的形状和位置。", "Compare L0 to L4 with the same light, material and camera.");
    } else if (t < demo::paths) {
        s.reflectionVector = true;
        s.shininess = 8.0f + 24.0f * (t - demo::reflection);
        ui.caption = tr("右侧切换到经典反射向量公式，提高高光指数可收窄亮斑。", "Switch Phong to the reflection-vector law and raise its shininess.");
    } else if (t < demo::texture) {
        s.level = 3;
        s.submission = t < demo::paths + 2 ? Submission::Indexed : (t < demo::paths + 4 ? Submission::Expanded : Submission::Immediate);
        ui.caption = tr("依次切换索引 VBO、展开 VBO 和 glVertex，比较顶点数量与画面。", "Switch indexed, expanded and immediate submission; compare counts and pixels.");
    } else if (t < demo::timing) {
        s.level = 3;
        s.textured = true;
        s.rotation = std::fmod(222.0f + rotationSpeed * (t - demo::texture), fullTurn);
        ui.rotate = true;
        ui.caption = tr("旋转球面，观察纹样经过高光时的变化和经度接缝。", "Watch the texture pass under the highlight and across the seam.");
    } else {
        s.level = maxLevel;
        ui.timings = true;
    }
}

// OpenGL returns the bottom scanline first. Save a lossless top-down RGBA frame.
void saveBackBuffer(const fs::path& path, int width, int height) {
    std::vector<unsigned char> rgba(std::size_t(width) * height * 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Could not read back the rendered frame");
    const auto stride = std::size_t(width) * 4;
    for (int row = 0; row < height / 2; ++row) {
        auto first = rgba.begin() + row * stride;
        std::swap_ranges(first, first + stride, rgba.begin() + (height - 1 - row) * stride);
    }
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not open PNG");
    auto write = [](void* context, void* data, int length) {
        static_cast<std::ofstream*>(context)->write(static_cast<const char*>(data), length);
    };
    if (!stbi_write_png_to_func(write, &file, width, height, 4, rgba.data(), width * 4) || !file)
        throw std::runtime_error("Could not write PNG");
}

// Use the same frame() function as the interactive window. Only the requested
// parameter varies within a series. No crop or colour transform is applied.
void gallery(GLFWwindow* window, Scene& scene, const fs::path& output) {
    UiState ui;
    for (int level = 0; level <= maxLevel; ++level) {
        auto store = [&](Settings settings, const char* series) {
            settings.level = level;
            ui.settings = settings;
            glfwPollEvents();
            frame(window, ui, scene);
            const auto name = std::string(series) + "-L" + std::to_string(level) + ".png";
            saveBackBuffer(output / name, captureWidth, captureHeight);
            glfwSwapBuffers(window);
        };
        store(Settings{}, "solid");
        Settings wire;
        wire.wireframe = true;
        store(wire, "wire");
        Settings classic;
        classic.reflectionVector = true;
        store(classic, "reflection");
        Settings side;
        side.lightAngle = 25;
        side.shininess = 112;
        store(side, "side");
    }
    std::cout << "Captured four series, each with " << maxLevel + 1 << " levels.\n";
}

enum class Capture { Stills, Video, Gallery };

// Capture into a fresh directory so a repeated run cannot mix frames or overwrite a session.
void capture(GLFWwindow* window, Scene& scene, const fs::path& output, Capture mode) {
    const bool video = mode == Capture::Video;
    if (fs::exists(output) && !fs::is_empty(output)) throw std::runtime_error("Choose an empty capture directory");
    fs::create_directories(output);
    if (video) fs::create_directories(output / "frames");
    int w, h;
    glfwGetFramebufferSize(window, &w, &h);
    if (w != captureWidth || h != captureHeight) throw std::runtime_error("Unexpected hidden framebuffer size");
    UiState ui;
    // Prime the font atlas and auto-fitting widgets before capturing the first real frame.
    frame(window, ui, scene);
    glfwSwapBuffers(window);
    if (mode == Capture::Gallery) {
        gallery(window, scene, output);
        return;
    }
    ui.rows = measure(scene);
    writeMeasurements(output / "benchmark.csv", ui.rows);
    struct Still { int frame; const char* name; };
    const Still stills[] = {
        {(demo::terms + 1) * fps, "ambient"}, {(demo::terms + 3) * fps, "diffuse"},
        {(demo::terms + 5) * fps, "full"}, {(demo::wire + 1) * fps, "sparse"},
        {(demo::wire + 3) * fps, "wire"}, {(demo::sweep + 1) * fps, "coarse"},
        {(demo::sweep + 3) * fps, "level1"}, {(demo::sweep + 5) * fps, "level2"},
        {(demo::sweep + 7) * fps, "level3"}, {(demo::sweep + 9) * fps, "fine"},
        {(demo::reflection + 2) * fps, "reflection"}, {(demo::paths + 1) * fps, "indexed"},
        {(demo::paths + 3) * fps, "expanded"}, {(demo::paths + 5) * fps, "immediate"},
        {(demo::texture + 3) * fps, "texture"}, {(demo::timing + 2) * fps, "timing"}
    };
    for (int i = 0; i < fps * demo::duration; ++i) {
        auto still = std::find_if(std::begin(stills), std::end(stills), [i](const Still& shot) { return shot.frame == i; });
        if (!video && still == std::end(stills)) continue;
        glfwPollEvents();
        demoState(ui, float(i) / fps);
        frame(window, ui, scene);
        if (still != std::end(stills)) saveBackBuffer(output / (std::string(still->name) + ".png"), w, h);
        if (video) {
            char name[32]; std::snprintf(name, sizeof(name), "frame_%05d.png", i);
            saveBackBuffer(output / "frames" / name, w, h);
        }
        glfwSwapBuffers(window);
    }
    std::cout << "Captured " << std::size(stills) << " stills";
    if (video) std::cout << " and " << fps * demo::duration << " frames at " << fps << " fps";
    std::cout << ".\n";
}

// Validate the CLI before creating a context. Only interactive mode opens a visible window.
int run(const std::vector<fs::path>& args) {
    const std::string cmd = args.empty() ? "" : args[0].u8string();
    if (cmd == "--help") {
        std::cout << "CGHW2 [--self-check | --benchmark FILE.csv | --snapshots DIR | --gallery DIR | --record DIR]\n";
        return 0;
    }
    const bool self = cmd == "--self-check";
    const bool output = cmd == "--benchmark" || cmd == "--snapshots" || cmd == "--gallery" || cmd == "--record";
    if (!(args.empty() || (self && args.size() == 1) || (output && args.size() == 2)))
        throw std::invalid_argument("Invalid arguments. Use --help for usage.");
    glfwSetErrorCallback([](int, const char* message) { std::cerr << "GLFW: " << message << '\n'; });
    if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_VISIBLE, args.empty() ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUS_ON_SHOW, args.empty() ? GLFW_TRUE : GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(captureWidth, captureHeight, "CGHW2 | Phong & Gouraud", nullptr, nullptr);
    if (!window) { glfwTerminate(); throw std::runtime_error("OpenGL compatibility context unavailable"); }
    glfwSetWindowSizeLimits(window, 1080, 640, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(args.empty() ? 1 : 0);
    if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_2_1) {
        glfwDestroyWindow(window); glfwTerminate();
        throw std::runtime_error("OpenGL 2.1 or later required");
    }
    std::cout << "Renderer: " << glGetString(GL_RENDERER) << "\nOpenGL: " << glGetString(GL_VERSION) << '\n';
    {
        GLint samples = 0;
        glGetIntegerv(GL_SAMPLES, &samples);
        std::cout << "Framebuffer samples: " << samples << '\n';
        Scene scene;
        if (self) checkScene(scene);
        else if (cmd == "--benchmark") writeMeasurements(args[1], measure(scene));
        else {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            configureUi();
            if (!ImGui_ImplGlfw_InitForOpenGL(window, true) || !ImGui_ImplOpenGL3_Init("#version 120"))
                throw std::runtime_error("GUI backend initialization failed");
            if (output) {
                const auto mode = cmd == "--record" ? Capture::Video :
                                  cmd == "--gallery" ? Capture::Gallery : Capture::Stills;
                capture(window, scene, args[1], mode);
            } else {
                UiState ui;
                double previous = glfwGetTime();
                while (!glfwWindowShouldClose(window)) {
                    glfwPollEvents();
                    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) break;
                    const double now = glfwGetTime();
                    if (ui.rotate) ui.settings.rotation = std::fmod(ui.settings.rotation + float(std::min(0.1, now - previous)) * rotationSpeed, fullTurn);
                    previous = now;
                    frame(window, ui, scene);
                    glfwSwapBuffers(window);
                }
            }
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
        }
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        return run(std::vector<fs::path>(argv + 1, argv + argc));
    } catch (const std::exception& error) {
        std::cerr << "CGHW2: " << error.what() << '\n';
        return 1;
    }
}
