# CGHW2 · 球体光照与顶点提交

左侧视口使用 OpenGL 固定管线的 Gouraud 着色，右侧视口使用 GLSL 片元着色器。两侧共享位置、法线、UV、材质、光源和相机。控制面板可调节网格密度、切换三种顶点提交方式，或测量单球的绘制耗时。

## 在 Windows 上构建

1. 在 Visual Studio 2026 Installer 中安装“使用 C++ 的桌面开发”，包含 MSVC x64/x86 工具、Windows SDK 和用于 Windows 的 C++ CMake 工具。显卡驱动须提供 OpenGL 2.1 或更新版本的兼容上下文，以支持固定管线。
2. 在含有 main.cpp 和 CMakeLists.txt 的工程目录打开 PowerShell。仓库中为 project，课程压缩包内为 CGHW2。GLFW、Dear ImGui 和 GLM 源码已随包提供。
3. 执行以下命令构建 Release 版本并启动。Visual Studio 也可以直接打开该文件夹，选用 vs2026-x64 预设和 Release 配置。

```powershell
$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot = & $vswhere -latest -version '[18,19)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath
if (-not $vsRoot) { throw '请用 Visual Studio Installer 补齐 C++ 和 CMake 组件。' }
$cmake = Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake --preset vs2026-x64
if ($LASTEXITCODE -ne 0) { throw 'CMake 配置失败。' }
& $cmake --build --preset release
if ($LASTEXITCODE -ne 0) { throw '编译失败。' }
.\build\bin\Release\CGHW2.exe
```

## 对照实验

| 操作 | 观察 |
| --- | --- |
| 程序从 L2 开始。切到 L0，左右拖动光源方位 | 高光经过一个大三角形时，比较左侧的顶点颜色插值与右侧的逐片元计算。 |
| 依次开启环境、漫反射和高光 | 观察均匀底色、背光边界和随视角变化的镜面亮斑。 |
| 显示线框，从 L0 调到 L4，再关闭线框 | 记录三角形数、轮廓和高光随网格加密的变化。 |
| 勾选“Phong 使用反射向量”，调节高光指数 | 右侧改用反射向量和视线的点积。取消勾选时两侧使用相同的半程向量模型，适合单独比较着色计算的位置。 |
| 依次选择索引 VBO、展开 VBO、glVertex | 画面使用相同的三角形次序。面板显示该路径的顶点记录和缓冲区字节，或每球的 glVertex 调用数。 |
| 启用纹理贴图和自动旋转 | 两侧共用一张程序生成的六瓣花纹贴图。底色随球转动，镜面反射在纹理调制后叠加，便于观察亮斑与接缝。 |
| 点击“测量绘制耗时” | 用固定相机和光源在同一 512 × 512 视口测量 L1 和 L4。完成计时含 glFinish 等待。点击“返回球体对照”继续操作。 |

Esc 退出。Windows 有微软雅黑时显示中文，其他环境使用英文控件。

## 命令行核验

在上述工程目录执行。截图、对照图和录像帧命令都要求使用新的或空的输出目录。命令行模式使用隐藏的 OpenGL 窗口。

```powershell
$program = '.\build\bin\Release\CGHW2.exe'
& $program --self-check
& $program --benchmark '.\benchmark.csv'
& $program --gallery '.\gallery'
& $program --snapshots '.\snapshots'
& $program --record '.\recording'
```

- 自检核对五档网格的数量、绕序、法线、经度缝和 UV 跨距。在每一档，分别用两种着色开关纹理，把展开 VBO 和 glVertex 与索引 VBO 逐像素对照，共 40 组。也可运行 `ctest --test-dir build -C Release --output-on-failure`。
- `--gallery` 输出 20 张 1280 × 720 原图。每组固定材质、相机和光源，只改变网格密度。solid 为默认实心，wire 提高环境项以显示背光边，reflection 将右侧换为经典反射向量，side 换到 25° 光源和 112 的高光指数。默认方位为 −33°，指数为 80，球体转角为 12°。
- `--self-check` 输出 512 × 512 单球视口的前景 RGB 差异。每个像素取两幅图中相应通道差的绝对值，先求三通道平均再求前景平均。另统计任一通道差至少为 12 的像素。程序请求 4 倍多重采样，控制台列出驱动实际分配的采样数。
- 计时 CSV 保存每种条件的提交中位数、完成中位数及完成时间的四分位数。截图模式生成 16 张代表帧与同次测量结果，录像模式额外输出 47 秒、24 fps 的 PNG 序列。

## 实现与来源

| 文件 | 职责 |
| --- | --- |
| [scene.cpp](scene.cpp) | 本次实现经纬球、纹理、静态顶点与索引缓冲、固定管线光照和三种提交方式。 |
| [shaders.hpp](shaders.hpp) | 本次编写 GLSL 1.20 顶点与片元着色器，导出观察空间位置及法线，求环境光、漫反射和镜面项。 |
| [experiment.cpp](experiment.cpp) | 本次实现图像对照、几何自检和交错顺序的分组计时。 |
| [main.cpp](main.cpp) | 本次实现场景界面、参数联动、演示时序和帧读取，PNG 压缩调用随 GLFW 提供的 stb_image_write。 |
| [CMakeLists.txt](CMakeLists.txt) | 沿用作业一的 GLFW、Dear ImGui 和 CMake 环境，增加课程 GLM、桌面 OpenGL 函数加载器和 ImGui OpenGL3 后端。 |

GLFW 3.3.8 提供窗口和上下文，其 deps 目录随附 glad 和 stb。Dear ImGui 1.90.4 提供 GUI 及两个后端。GLM 0.9.9.8 取自作业二下发的 glm.rar，包含于 include/glm。外部库保留随附声明。[GLFW 许可证](third_party/glfw/LICENSE.md) · [Dear ImGui 许可证](third_party/imgui/LICENSE.txt) · [GLM 许可证](include/glm-copying.txt)
