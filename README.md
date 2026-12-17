# 球面上的高光从哪里来？

左侧用 OpenGL 固定管线在顶点计算颜色，再把颜色插值到三角形内部。右侧先插值法线，再用 GLSL 逐片元计算光照。下图中，球的轮廓已经接近圆形，左侧的亮斑还带着折角。

![L2 实拍。左侧 Gouraud 的亮斑有折角，右侧 Phong 的亮斑接近圆形。](materials/gallery/solid-L2.png)

[实验报告（PDF，5 页）](R-HW2-public.pdf) · [47 秒演示视频](V-HW2.mp4) · [构建与操作](project/README.md) · [着色器](project/shaders.hpp) · [提出问题或建议](https://github.com/Sebs-9/cg-hw2-lighting/issues/new)

## 同一束光下的五档网格

视频 00:16–00:26 每两秒加密一次网格。点光源方位固定为 −33°，球体转角 12°，高光指数 80。默认两侧都使用半程向量求镜面项，以便单独观察计算位置对高光的影响。

点击表内的链接可查看 1280 × 720 的原始画面。右侧换用反射向量时，左侧仍保持固定管线。另一组把光移到 25°，高光指数提高到 112。

| 网格 | 三角形数 | 实心对照 | 线框 | 右侧用反射向量 | 换光源与指数 | 平均 RGB 绝对差¹ |
| :-- | --: | :-- | :-- | :-- | :-- | --: |
| L0 | 120 | [宽而偏斜](materials/gallery/solid-L0.png) | [网格](materials/gallery/wire-L0.png) | [反射向量](materials/gallery/reflection-L0.png) | [侧光](materials/gallery/side-L0.png) | 7.6965 |
| L1 | 528 | [边界呈菱形](materials/gallery/solid-L1.png) | [网格](materials/gallery/wire-L1.png) | [反射向量](materials/gallery/reflection-L1.png) | [侧光](materials/gallery/side-L1.png) | 2.2436 |
| L2 | 2,208 | [局部仍有折角](materials/gallery/solid-L2.png) | [网格](materials/gallery/wire-L2.png) | [反射向量](materials/gallery/reflection-L2.png) | [侧光](materials/gallery/side-L2.png) | 0.8769 |
| L3 | 9,024 | [趋近圆斑](materials/gallery/solid-L3.png) | [网格](materials/gallery/wire-L3.png) | [反射向量](materials/gallery/reflection-L3.png) | [侧光](materials/gallery/side-L3.png) | 0.2237 |
| L4 | 36,480 | [两侧接近重合](materials/gallery/solid-L4.png) | [网格](materials/gallery/wire-L4.png) | [反射向量](materials/gallery/reflection-L4.png) | [侧光](materials/gallery/side-L4.png) | 0.0564 |

¹ 用默认实心设置，在 512 × 512 的同一个视口分别绘制两条路径，读取前景 RGB，按 0–255 色阶求逐通道绝对差的平均值。实心列描述左侧高光的变化。[完整自检输出](materials/measurements/self-check.txt)

L0 的两个球都有棱角，右侧的面内高光却已经圆滑。到 L4，默认设置下两侧的亮斑基本重合。只把右侧改用反射向量，即使指数同为 80，右侧亮斑也更窄。这个变化来自镜面公式。

## 网格、纹理和提交开销

[球面构造与绘制](project/scene.cpp)按经纬方向加密网格。经度缝两侧的位置和法线相同，纹理坐标分别取 0 和 1。每个极点按扇区单独分配纹理坐标。下图的六瓣花纹由程序生成，球转动时，花纹从亮斑下方经过。

![L3 球面纹理实拍，花纹与镜面项分开计算。](materials/gallery/texture.png)

[计时和逐像素核对](project/experiment.cpp)使用同一三角形序列。五档网格、两种着色、开关贴图，分别以展开 VBO、glVertex 对照索引 VBO，共 40 组。在本机各组最大通道差均为 0。

| L4 每球 | 方式所需缓冲或调用 | 完成时间中位数 |
| :-- | --: | --: |
| 索引 VBO | 1,036,768 B | 0.4642 ms |
| 展开 VBO | 3,502,080 B | 0.5762 ms |
| glVertex | 109,440 次顶点调用 | 6.9915 ms |

以上三行均为逐片元着色，关闭纹理。测试使用 Intel Iris Xe、4 倍多重采样、Release 构建。每轮绘制 8 次，轮换顺序，取 11 轮中位数。完成时间包含 glFinish 等待。贴图会一并切换材质，时间差反映整个绘制条件的变化。[计时原始记录](materials/measurements/benchmark.csv)

## 想讨论的两个问题

1. 对照 [L2 实心](materials/gallery/solid-L2.png) 和 [L3 线框](materials/gallery/wire-L3.png)，经纬球极区的三角形较窄。在三角形预算相近时，改用边中点细分并投影回球面，会怎样影响极区的高光和纹理分布？
2. [L4 默认公式](materials/gallery/solid-L4.png) 和 [L4 反射向量](materials/gallery/reflection-L4.png) 的高光宽度不同。除了固定指数，再补一组匹配亮斑半高宽的结果，是否更容易看清两种公式的差别？

欢迎在 [Issues](https://github.com/Sebs-9/cg-hw2-lighting/issues) 留下观察到的档位、光源和画面，或直接指出相关代码位置。
