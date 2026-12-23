# MusicShow · 音乐可视化播放器

> **AI 声明**：本项目从需求构思、架构设计、全部源码、界面与素材到本文档，全程由 AI（人工智能）编写完成，未经人工逐行手写。代码与文档可能存在疏漏，使用与二次开发前请自行审阅、测试与评估。

MusicShow 是一款基于 **JUCE 8 / C++20** 的 Windows 桌面音乐可视化工具，把实时音频分析、多层视觉特效、东方 Project 风格弹幕玩法、外观预设与离线视频导出整合在一个界面里。既可以作为音乐播放器实时全屏演示，也可以把当前视觉效果离线渲染成带透明通道的视频，交给剪辑软件或网页使用。

---

## 目录

- [功能特性](#功能特性)
- [本地部署](#本地部署)
- [使用指南](#使用指南)
- [数据与配置目录](#数据与配置目录)
- [改造与扩展指南](#改造与扩展指南)
- [项目结构](#项目结构)
- [自检与调试命令](#自检与调试命令)
- [说明与限制](#说明与限制)

---

## 功能特性

### 音频播放

- 播放列表管理：
  - 可拖拽音频文件或文件夹到列表，或通过「添加音乐」多选文件、「添加文件夹」批量导入。
  - 添加文件夹时会递归扫描其中（含子文件夹）所有支持的音频文件，自动去重后按路径排序加入列表。
  - 自动记住播放列表、上次选中的曲目以及上次添加的文件 / 文件夹路径；下次启动时自动恢复列表并加载上次曲目（不自动播放，按播放键即可继续），再次打开添加对话框时也会定位到上次添加的路径。
- 支持格式：`wav`、`mp3`、`flac`、`ogg`、`aiff`、`aif`、`m4a`、`wma`、`aac`。
- 播放 / 暂停 / 停止、进度拖动定位、音量控制、时间显示。
- 音频线程通过无锁 FIFO 把采样送给分析器，实时计算频谱、波形、低频 / 中频 / 高频能量，并估算 BPM。

### 实时可视化

- 内置 **17 种可视化效果图层**，可自由叠加组合：

  | typeId | 名称 | typeId | 名称 |
  | --- | --- | --- | --- |
  | `spectrum_bars` | 频谱柱状图 | `waveform` | 波形图 |
  | `radial_spectrum` | 圆形频谱 | `particles` | 粒子星云 |
  | `spectrum_curve` | 频谱曲线 | `fireworks` | 烟花 |
  | `mirror_spectrum` | 对称频谱 | `spectrogram_waterfall` | 频谱瀑布 |
  | `spectrum_wall_3d` | 3D 频谱墙 | `bass_pulse_ripple` | 低音脉冲波纹 |
  | `mesh_grid` | 几何网格 | `particle_cloud_spectrum` | 粒子云频谱 |
  | `lissajous_scope` | 示波器利萨茹 | `spectrum_mountains` | 频谱山脉 |
  | `kaleidoscope` | 万花筒 | `audio_ribbon` | 音频丝带 |
  | `sound_sphere` | 声波星球 | | |

- 图层操作：添加 / 删除 / 上移 / 下移 / 显隐切换。
- 每个图层可调：主色、次色、双色渐变开关、不透明度、混合模式（正常 / 叠加 / 滤色 / 正片叠底）以及各自专属参数（支持普通数值、布尔开关、区间双值参数）。
- **效果参数配置**：在「层设置 → 配置预设」中可把当前效果的颜色、渐变、不透明度、混合模式与全部参数保存为命名配置（同名覆盖，可删除）；之后「添加效果」画廊中该效果的卡片下方会出现配置下拉框，选择配置即可按该配置直接添加，已添加的效果切换配置时也会立即套用（选「默认参数」恢复默认），无需每次重新调参。
- 基于 JUCE 8 在 Windows 下的 Direct2D 原生渲染与 VBlank 驱动，画布按全分辨率逐帧合成。

### 外观与预设

- 背景模式：
  - **无背景**：透明画布，预览用棋盘格示意，用于导出透明视频。
  - **自定义颜色**：顶部色 → 底部色渐变。
  - **背景图**：图片铺满 + 可调明暗遮罩。
  - **视频背景**：循环播放所选视频（静音）+ 可调明暗遮罩；通过 ffmpeg 子进程实时解码到画布，未选择视频或解码不可用时自动回退为自定义颜色渐变。MP4 导出时按导出帧率逐帧同步解码同一背景视频（自动循环）。
- 主题与后期：背景色、强调色、Bloom 辉光、暗角、鼓点整屏脉冲、胶片颗粒、角落 HUD 开关。
- **一键风格预设**（5 种）：赛博朋克、极简、蒸汽波、海洋、节日，一键套用配色 + 图层组合。
- **自定义预设**：把当前主题 + 全部图层及参数保存为命名预设，在顶部下拉框中选择即恢复；支持保存会话并在下次启动时自动恢复上次外观。

### 弹幕系统（东方 Project 风格）

- 弹幕规则编辑器：自定义弹幕名称、配色、发射器、阵型、弹丸样式、速度 / 寿命 / 尺寸 / 间隔等参数区间，保存为规则文件（`danmaku/<id>.json`）。
- 已保存的弹幕会出现在「添加效果」画廊的「自定义弹幕」分区，可像内置效果一样作为图层叠加、调色并写入预设。
- **弹幕躲避玩法**（弹幕图层的 `dodge` 参数，默认关闭）：
  - 方向键 / `WASD` 移动自机，`Shift` 低速移动并显示判定点，`空格` / `X` 灵击（清屏并获得无敌），`R` / `Enter` 重新开始。
  - 支持擦弹、被弹、残机、Bomb、结算等规则；自机为矢量绘制的红白巫女背影贴图。
  - 图层参数可调躲避开关、移动速度、判定半径、残机数、Bomb 数。
  - 离线导出时自动切换为演出模式（自机待机、不读取键盘、不显示 HUD 与结算）。

### 视频导出

- 输出格式：
  - **MP4 (H.264)**：常规视频，无透明通道。
  - **MOV (ProRes 4444)**：带真实 Alpha 通道，适合导入剪辑软件。
  - **WebM (VP9 Alpha)**：带真实 Alpha 通道，适合浏览器与网页。
- 可选分辨率：1280×720、1920×1080、2560×1440、竖屏 1080×1920。
- 可选帧率：30 / 60 FPS；时长：整首 / 10 / 30 / 60 / 120 秒。
- 离线渲染使用渲染器克隆，不影响实时预览；导出进度可查看、可取消。
- MP4 导出会按当前画布背景渲染（含背景图与循环播放的视频背景）；MOV / WebM 始终输出透明背景并忽略当前背景模式。
- 依赖外部 `ffmpeg` 编码；视频背景解码同样依赖 ffmpeg。

### 全屏演示

- `F11`、`Esc` 或双击画布切换演示模式：仅可视化画布全屏，隐藏工具栏与侧栏，右上角短暂显示退出提示。

---

## 本地部署

### 环境要求

| 项目 | 要求 |
| --- | --- |
| 操作系统 | Windows 10 / 11（当前仅在此平台构建验证） |
| CMake | ≥ 3.22 |
| C++ 标准 | C++20 |
| 编译器 | MinGW-w64 g++（项目使用 w64devkit）或 MSVC（CMake 中已做 `/utf-8` 适配） |
| 构建工具 | Ninja（推荐）或 Visual Studio 生成器 |
| JUCE | **8.0.15**，需手动放置到 `tools/JUCE-8.0.15` |
| ffmpeg | 可选，视频背景预览与视频导出需要；需在 `PATH` 中或导出对话框中填写完整路径 |

> 注意：`.gitignore` 忽略了 `build/` 和 `tools/`，仓库中**不包含** JUCE 源码与编译器工具链，克隆后需要自行准备。

### 1. 获取源码

```bash
git clone https://github.com/NikolaZhang/music-show.git
cd music-show
```

### 2. 准备依赖

**（1）JUCE 8.0.15**

从 JUCE 官方仓库（<https://github.com/juce-framework/JUCE>）获取 `8.0.15` 版本源码，放到：

```
tools/JUCE-8.0.15/
```

`CMakeLists.txt` 通过 `add_subdirectory(tools/JUCE-8.0.15 JUCE)` 引入，目录名和层级必须一致。

**（2）编译器工具链（任选其一）**

- 方式 A（项目当前使用）：下载 [w64devkit](https://github.com/skeeto/w64devkit)，解压到 `tools/w64devkit/w64devkit/`，其中包含 `gcc.exe` / `g++.exe` / `cmake` / `ninja`。可将 `tools/w64devkit/w64devkit/bin` 加入 `PATH`，或按下方命令显式指定编译器。
- 方式 B：安装 Visual Studio（含 C++ 桌面开发负载）与 CMake，用 VS 生成器构建。

**（3）ffmpeg（可选，导出用）**

安装 ffmpeg 并确保命令行可执行 `ffmpeg`；否则在「导出视频」窗口中把「ffmpeg 路径」改为 `ffmpeg.exe` 的完整路径。

### 3. 配置与构建

在 Git Bash 中（与项目当前构建配置一致，Ninja + w64devkit）：

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$PWD/tools/w64devkit/w64devkit/bin/gcc.exe" \
  -DCMAKE_CXX_COMPILER="$PWD/tools/w64devkit/w64devkit/bin/g++.exe"

cmake --build build
```

> 若已在 `PATH` 中提供 `gcc`/`g++`/`ninja`，可省略 `-DCMAKE_C_*_COMPILER` 参数。

构建产物：

```
build/MusicShow_artefacts/Release/MusicShow.exe
```

双击运行即可。若链接时报 `cannot open output file ... Permission denied`，说明旧的 `MusicShow.exe` 仍在运行，关闭后重新执行 `cmake --build build`。

### 4. 运行

```bash
./build/MusicShow_artefacts/Release/MusicShow.exe
# 或启动时直接加载音频
./build/MusicShow_artefacts/Release/MusicShow.exe --open "D:/music/song.mp3"
```

---

## 使用指南

1. **添加音乐**：把音频文件或文件夹拖进左侧播放列表，或点击「添加音乐」选择文件、点击文件夹图标按钮「添加文件夹」扫描整个目录（含子文件夹）中的音频。播放列表与上次添加的路径会自动保存，下次启动自动恢复。
2. **添加效果**：点击左下「添加效果」，在画廊中选择内置效果或自定义弹幕；列表中的图层可调整顺序、显隐，并在下方「层设置」里修改颜色、渐变、不透明度、混合模式与参数。
3. **保存 / 选择效果配置**：在「层设置 → 配置预设」行点击保存图标，把当前效果的全部设置存为命名配置；再次添加同类效果时，在「添加效果」画廊对应卡片下方的下拉框里选中该配置即可直接套用，也可在层设置下拉框中切换配置或删除。
4. **一键风格**：顶部第二行左侧「一键风格…」下拉框选择预设，立即套用整套配色与图层组合。
5. **保存 / 加载自定义预设**：点击「保存预设」图标把当前主题 + 图层状态保存为命名预设；之后在「选择预设…」下拉框选中即可立即应用（旁边的加载图标按钮可重复应用当前选中项）。
6. **外观与背景**：点击调色板图标打开「外观与背景设置」，切换无背景 / 自定义颜色 / 背景图 / 视频背景；视频背景模式可「选择视频」并调整视频明暗，调整颜色、背景图明暗与角落 HUD。
7. **弹幕新建**：点击效果层区域的弹幕图标打开弹幕编辑器，编辑并保存规则后可作为图层使用；打开弹幕图层的躲避玩法开关即可用键盘游玩。
8. **导出视频**：点击「导出视频」，选择分辨率、帧率、时长与格式后开始渲染；MP4 会按当前画布背景（含视频背景）渲染，透明视频请选择 MOV / WebM 格式并把背景模式切到「无背景」。
9. **全屏演示**：`F11` 或双击画布进入，`Esc` / `F11` 退出。

---

## 数据与配置目录

用户数据保存在 Windows 应用数据目录：

```
%APPDATA%\MusicShow\
├── presets\<预设名>.json              # 命名预设（主题 + 图层序列化）
├── effect_presets\<效果typeId>.json   # 按效果类型保存的参数配置（可多份命名配置）
├── danmaku\<id>.json                  # 自定义弹幕规则
├── playlist.json                      # 上次的播放列表、当前曲目与上次添加的路径
└── last_session.json                  # 上次退出时的主题与图层，启动时自动恢复
```

- 预设名直接作为文件名，Windows 不允许的字符（`\ / : * ? " < > |`）会替换为下划线。
- 播放列表 JSON 结构为 `{ "version": 1, "files": [...], "currentFile": "...", "lastAddedPath": "..." }`；启动恢复时会自动跳过磁盘上已不存在的文件。
- 预设 JSON 结构为 `{ "version": 1, "theme": {...}, "layers": [...] }`，包含主题颜色 / 背景模式 / 后期效果 / HUD 以及每个图层的类型、颜色、混合模式、显隐与全部参数（区间参数上限以 `参数id#max` 存储）。主题中的 `backgroundImage` / `backgroundVideo` 保存所选媒体文件的绝对路径，`backgroundImageOpacity` / `backgroundVideoOpacity` 分别保存背景图与视频的明暗。
- 效果配置按效果类型分文件，结构为 `{ "version": 1, "typeId": "...", "configs": [ { "name": "...", "settings": {...} } ] }`；`settings` 与预设中单个图层的颜色 / 渐变 / 不透明度 / 混合模式 / 参数使用同一字段格式（不含名称与显隐）。
- 升级后如果旧预设缺少新增字段（如 Bloom、暗角、颗粒、HUD），加载时会沿用当前值；重新保存一次即可写入完整字段。

---

## 改造与扩展指南

项目按「音频 / 核心 / 可视化 / 界面 / 导出」分层，所有可视化效果通过工厂注册表解耦，扩展新功能通常不需要改动主流程。

### 项目结构

```
Source/
├── Main.cpp                 # 应用入口、主窗口与各类命令行自检
├── Audio/
│   ├── AudioEngine.*        # 解码、播放控制、音频线程回调监控
├── Core/
│   ├── SampleFifo.*         # 音频线程 → 界面线程的无锁采样 FIFO
│   ├── SpectrumAnalyzer.*   # FFT 频谱 / 波形 / 频段能量分析
│   ├── BpmEstimator.h       # BPM 估算
│   ├── AnalysisFrame.h      # 单帧分析数据结构
│   ├── Theme.h              # 全局外观：背景、颜色、后期、HUD
│   ├── PresetStore.*        # 主题 + 图层 JSON 序列化、预设与会话存取
│   ├── VideoBackground.*    # 视频背景解码：ffmpeg 管道实时播放器（预览）与顺序读取器（导出）
│   ├── EffectPresetStore.*  # 按效果类型保存的参数配置存取
│   ├── PlaylistStore.*      # 播放列表持久化、音频扩展名识别与文件夹递归扫描
│   ├── StylePresets.h       # 内置一键风格预设
│   ├── DanmakuStore.*       # 自定义弹幕存储与注册
│   ├── ColorMapping.h       # 色彩映射
│   └── ColorExtractor.h     # 颜色提取
├── Visual/
│   ├── VisualizerLayer.*    # 可视化层抽象基类与参数存取
│   ├── LayerRegistry.*      # 图层工厂注册表（内置 + 自定义）
│   ├── VisualizerRenderer.* # 背景 / 图层合成 / Bloom / 暗角 / 脉冲 / 颗粒
│   ├── Layers/
│   │   ├── BuiltinLayers.*  # 17 种内置效果
│   │   └── DanmakuLayer.*   # 弹幕图层（驱动弹幕引擎与躲避玩法）
│   ├── DanmakuPattern.*     # 弹幕规则数据与序列化
│   ├── DanmakuEngine.*      # 弹幕模拟、碰撞、批量渲染
│   ├── DanmakuGame.*        # 躲避玩法：自机、擦弹、灵击、残机、结算
│   ├── CharacterSprite.*    # 矢量立绘烘焙与绘制
│   └── HudOverlay.h         # 角落 HUD
├── UI/
│   ├── MainComponent.*      # 主界面布局、工具栏、预设交互
│   ├── VisualizerCanvas.*   # 画布绘制、VBlank 推进、背景图加载与视频背景解码驱动
│   ├── SidePanels.*         # 播放列表、图层列表与层设置、效果画廊
│   ├── AppearanceDialog.*   # 外观与背景设置
│   ├── DanmakuDialog.*      # 弹幕编辑器
│   ├── ExportDialog.*       # 导出设置
│   ├── ParamWidgets.*       # 参数控件（颜色按钮、区间滑块等）
│   ├── AppIcons.*           # 矢量图标与按钮
│   └── AppLookAndFeel.*     # 全局视觉风格与配色
├── Export/
│   └── VideoExporter.*      # 离线渲染帧并通过管道交给 ffmpeg 编码
└── Resources/
    └── AppIcon.png          # 应用图标母版
```

### 1. 新增可视化效果层

**步骤一**：在 `Source/Visual/Layers/BuiltinLayers.h`（或新建自己的 `.h/.cpp`）中继承 `ms::VisualizerLayer`：

```cpp
class MyLayer final : public VisualizerLayer
{
public:
    juce::String getTypeId() const override { return "my_layer"; }
    juce::String getDisplayName() const override { return "我的效果"; }
    juce::Colour getDefaultColour() const override { return juce::Colour (0xff4dd0e1); }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;
};
```

**步骤二**：实现参数与绘制：

```cpp
std::vector<LayerParameter> MyLayer::getParameters() const
{
    // id, 显示名, min, max, 默认值, 是否布尔, 后缀, 参数类型, 区间默认上限
    return {
        { "size", "大小", 0.1f, 1.0f, 0.5f },
        { "style", "样式", 0.0f, 1.0f, 0.0f, true },
        { "speed", "速度区间", 0.1f, 3.0f, 1.0f, false, "", ParameterKind::range, 2.0f }
    };
}

void MyLayer::render (juce::Graphics& g, const VisualContext& ctx)
{
    const float size = param ("size", 0.5f);
    const float bass = ctx.frame != nullptr ? ctx.frame->bass : 0.0f;
    // 使用 colourAt(0..1) 取主次渐变色，按 ctx.width / ctx.height 归一化坐标绘制
}
```

要点：

- `VisualContext` 提供画布宽高、时间、帧间隔、播放进度、`AnalysisFrame`（`spectrum`、`waveform`、`level`、`bass`、`mid`、`treble`）、当前主题 `theme` 以及 `offline`（导出离线模式标记）。
- 参数通过 `param(id, fallback)` / `paramRange(id, min, max)` 读取；所有 `getParameters()` 中声明的参数会自动出现在「层设置」里，并随预设与会话序列化。
- 区间参数（`ParameterKind::range`）使用 `kind = range` 和 `defaultMaxValue`，存储时上限写为 `id#max`。
- 若新增了 `.cpp` 文件，记得加入 `CMakeLists.txt` 的 `target_sources`。

**步骤三**：在 `Source/Visual/LayerRegistry.cpp` 构造函数中注册：

```cpp
entries["my_layer"] = { "我的效果", [] { return std::make_unique<MyLayer>(); } };
```

注册后会自动出现在「添加效果」画廊中，并可被 `StylePresets` 引用。

### 2. 新增一键风格预设

1. 在 `Source/Core/StylePresets.h` 的 `enum Preset` 中追加枚举项（顺序决定 `id - 1` 映射）。
2. 在 `getNames()` 中追加对应中文名。
3. 在 `apply()` 的两个 `switch` 中分别设置 `theme` 配色 / 后期参数，以及要重建的图层组合（`renderer.clearLayers()` + `addLayer(typeId, 自定义名)`）。
4. 在 `Source/UI/MainComponent.cpp` 构造函数的 `styleComboBox.addItem("名称", id)` 中同步添加一项，`id` 与枚举顺序对应。

### 3. 扩展主题字段与序列化

1. 在 `Source/Core/Theme.h` 添加字段并给默认值。
2. 在 `Source/Core/PresetStore.cpp` 的 `themeToJson` / `themeFromJson` 中成对增加读写，保持旧预设向后兼容（用 `hasProperty` 判断）。
3. 在需要的地方消费该字段（`VisualizerRenderer.cpp` 后期处理、`VisualizerCanvas.cpp` 画布绘制、`AppearanceDialog.cpp` 提供开关等）。

### 4. 新增视频导出格式

1. 在 `Source/Export/VideoExporter.h` 的 `ExportSettings::OutputFormat` 中追加枚举。
2. 在 `Source/Export/VideoExporter.cpp` 中按格式拼接 ffmpeg 参数（编解码器、像素格式、透明处理、封装选项）。
3. 在 `Source/UI/ExportDialog.cpp` 的 `formatBox` 中追加选项并维护扩展名映射。
4. 透明格式需要配合 `setTransparentBackground` / 无背景模式输出 Alpha；导出用的渲染器克隆默认开启离线模式。

### 5. 弹幕规则与玩法扩展

- 新增弹幕规则通常无需改代码：在界面「新建弹幕」中编辑并保存即可，规则保存在 `danmaku/<id>.json`。
- 扩展规则字段：修改 `Source/Visual/DanmakuPattern.h/.cpp` 的字段、默认值与 `toJson / fromJson`；编辑器界面在 `Source/UI/DanmakuDialog.*`。
- 扩展弹幕行为 / 渲染：`Source/Visual/DanmakuEngine.*`（发射、运动、碰撞、分桶批量绘制）与 `Source/Visual/DanmakuGame.*`（自机操作、擦弹、灵击、残机、结算）。
- 修改自机外观：`Source/Visual/CharacterSprite.*`。

### 6. 界面与图标定制

- 全局配色、圆角、控件绘制集中在 `Source/UI/AppLookAndFeel.*`。
- 图标均为矢量路径，定义在 `Source/UI/AppIcons.*`（`IconGlyph` 枚举 + 路径生成）。
- 主界面布局在 `Source/UI/MainComponent.cpp` 的 `resized()` 与 `paint()`。
- 调试渲染性能可在启动时加 `--perf-log frame.log`，在画布上按秒追加 FPS 与耗时。

---

## 自检与调试命令

`MusicShow.exe` 内置多组命令行自检与截图模式（不进入交互界面，执行完自动退出）：

| 命令 | 作用 |
| --- | --- |
| `--selftest-ui <out.png>` | 主界面离屏截图 |
| `--selftest-dialogs <dir> [bgImage] [bgVideo]` | 外观 / 导出对话框各背景模式截图 |
| `--selftest-video-bg <video> <dir>` | 视频背景自检：主题序列化、渲染器绘制 / 回退、顺序解码循环与实时解码帧、合成截图 |
| `--selftest-effect-presets <dir>` | 效果参数配置存取、外观预设序列化回归与界面截图 |
| `--selftest-playlist <dir>` | 文件夹扫描、去重、播放列表持久化 / 恢复逻辑与界面截图 |
| `--selftest-danmaku <dir>` | 弹幕存储、引擎渲染、编辑器截图与断言 |
| `--selftest-dodge <dir>` | 躲避玩法逻辑与截图 |
| `--selftest-layers <dir>` | 各效果层渲染测试 |
| `--selftest-icons <dir>` | 图标绘制测试 |
| `--selftest-perf <out.log>` | 渲染耗时测量 |
| `--selftest-play <audio> <log>` | 播放与音频 FIFO 自检 |
| `--selftest-export <audio> <out> [mp4\|mov\|webm] [bgVideo]` | 离线导出链路自检（提供 `bgVideo` 时以视频背景模式导出） |
| `--export-app-icon <icon.png> [size]` | 导出应用图标母版 PNG |
| `--open <audio>` | 启动时直接加载音频 |
| `--perf-log <frame.log>` | 实时渲染帧率 / 耗时日志 |

示例：

```bash
./build/MusicShow_artefacts/Release/MusicShow.exe --selftest-danmaku build/danmaku_selftest
./build/MusicShow_artefacts/Release/MusicShow.exe --selftest-export song.mp3 out.mov mov
```

---

## 说明与限制

- **平台**：当前仅在 Windows 上构建与验证，其他平台未适配。
- **ffmpeg 依赖**：未安装 ffmpeg 时实时预览、预设、弹幕玩法均正常，仅视频导出与视频背景不可用；导出窗口可填写 `ffmpeg.exe` 完整路径，但**视频背景的实时预览固定调用 PATH 中的 `ffmpeg`**（找不到时画布自动回退为自定义颜色渐变，并在画布右上角标记「解码不可用」）。
- **视频背景**：使用 ffmpeg 子进程管道解码为 BGRA 原始帧（预览 960×540 按原帧率循环，导出按导出帧率同步取帧并限制长边 1920）；视频静音，仅作背景画面，支持 ffmpeg 可解码的常见格式（MP4 / MOV / WebM / MKV / AVI 等），不支持透明通道作为背景。导出时若所选视频无法解码会直接报错并中止；未选择视频则回退为颜色渐变。
- **透明视频**：需同时满足「输出格式为 MOV / WebM」+「背景模式为无背景」，MP4 格式不保留 Alpha 通道；MOV / WebM 始终忽略当前背景（包括视频背景），输出透明画面。
- **性能**：画布依赖 JUCE 8 在 Windows 下的 Direct2D 原生渲染与 VBlank 驱动；若使用软件渲染或远程桌面环境，帧率可能下降。
- **依赖与许可**：项目依赖 JUCE 8.0.15，使用前请遵守 JUCE 的许可协议；本仓库不附带 JUCE 源码。
- **AI 生成声明**：本项目全部内容由 AI 生成，不保证无缺陷；请自行验证后再用于生产或分发。
