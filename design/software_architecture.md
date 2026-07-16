# FocusToDo 软件架构规划

## 1. 文档目标

本文档定义 FocusToDo 桌面应用的总体架构和首期实现边界。开发原型以 `web_prototype_v5.html` 为交互参考，但产品名称、页面关系和窗口行为以本文档为准。

技术栈：

- C++17
- 跨平台 UI：Dear ImGui
- 平台窗口抽象：IPlatformWindow
- 渲染抽象：IRenderer
- Windows 适配器：Win32 + DirectX 11 + DirectComposition
- Linux 适配器：GLFW + OpenGL
- 配置与业务数据：JSON
- 日志：spdlog
- 构建：CMake

ImGui 只负责跨平台 UI 控件和布局，不负责创建系统窗口，也不直接实现无边框、透明、置顶、任务栏显示等操作。这些能力由平台适配器实现，UI 层只能通过统一接口提出请求。

## 2. 产品形态

FocusToDo 只有一个应用实例和一个主窗口，但窗口有两种显示模式。

### 2.1 主界面模式（Home）

主界面是程序默认启动界面，对应原型中的“Home 后台”，但正式产品不再使用“后台”这个名称。

主要功能：

- 项目推进与任务统计
- 项目树和项目详情
- 时间线归档
- 搜索、新建项目、数据管理
- 右上角“贴到桌面”按钮

窗口特征：

- 无系统边框，使用自绘标题栏
- 默认尺寸建议为 `1200 × 760`
- 可调整大小、最小化和最大化
- 背景可在设置中切换为不透明、半透明或透明
- 显示在任务栏

### 2.2 桌面窗口模式（Desktop Widget）

用户点击主界面右上角的“贴到桌面”后，当前窗口切换为紧凑桌面窗口，而不是打开第二个窗口。

主要功能：

- 浏览任务树
- 快速添加节点
- 切换任务状态
- 收集箱、项目和今天入口
- 返回主界面、折叠和置顶控制

窗口特征：

- 无边框、紧凑、背景可透明
- 默认尺寸建议为 `420 × 620`
- 默认不在任务栏显示
- 保存独立的位置、尺寸和折叠状态
- “始终置顶”是独立开关，不与“贴到桌面”混为一体

首期“贴到桌面”定义为切换成桌面小组件窗口，不使用未公开的 WorkerW 接口把窗口强行嵌入 Windows 桌面层。若未来必须实现“永远位于普通窗口下方、桌面图标上方”，再单独增加实验性 Desktop Host 模块。

### 2.3 模式转换

```text
程序启动
   │
   ▼
主界面模式 ── 点击“贴到桌面” ──▶ 桌面窗口模式
   ▲                                  │
   └──────── 点击 Home/返回主界面 ────┘
```

切换模式时保留当前选中节点、任务状态和业务数据，只切换窗口样式、窗口尺寸及 UI 布局。

## 3. 总体架构

```mermaid
flowchart TD
    Entry[FocusToDo 程序入口] --> App[Application]
    App --> Window[Platform Window]
    App --> Renderer[Renderer]
    App --> UI[UI Layer]
    App --> Service[Application Services]
    UI --> State[AppState]
    Service --> State
    Service --> Domain[Domain Model]
    Service --> Storage[Storage]
    Window --> Win32[Windows: Win32Window]
    Window --> GLFW[Linux: GlfwWindow]
    Renderer --> DX11[Windows: DX11 + DirectComposition]
    Renderer --> OpenGL[Linux: OpenGL]
    Storage --> Json[JSON Repository]
    Service --> Log[spdlog]
```

架构原则：

- UI 不直接读写文件。
- 业务模型不依赖 ImGui 或任何平台窗口、渲染 API。
- 窗口模式切换由 Application 统一协调。
- 平台代码集中在 `platform`，避免系统 API 扩散到业务层和 UI 层。
- 所有用户数据修改通过命令或服务完成，修改后统一持久化。

## 4. 建议目录结构

```text
src/
├─ app/
│  ├─ application.h/.cpp          # 生命周期、主循环、模块协调
│  ├─ app_state.h/.cpp            # 当前页面、选择、筛选、窗口模式
│  └─ app_command.h               # UI 发出的业务命令
├─ core/
│  ├─ model/
│  │  ├─ node.h/.cpp              # Node、Tag、TaskStatus
│  │  └─ project_stats.h/.cpp     # 项目进度统计
│  ├─ service/
│  │  ├─ node_service.h/.cpp      # 新增、删除、移动和状态流转
│  │  └─ timeline_service.h/.cpp  # 时间线事件生成
│  └─ utils/
│     └─ logger.h
├─ platform/
│  ├─ window.h                    # 跨平台窗口接口
│  ├─ renderer.h                  # 渲染器接口
│  ├─ windows/
│  │  ├─ win32_window.h/.cpp       # Windows 窗口、消息循环和 DPI
│  │  ├─ window_style.h/.cpp       # Windows 窗口样式切换
│  │  ├─ dx11_renderer.h/.cpp      # D3D11 和 ImGui DX11 后端
│  │  └─ composition_surface.h/.cpp# DirectComposition 透明交换链
│  └─ linux/
│     ├─ glfw_window.h/.cpp        # GLFW 窗口和事件处理
│     ├─ window_style.h/.cpp       # Linux 窗口模式切换
│     └─ opengl_renderer.h/.cpp    # OpenGL 和 ImGui OpenGL 后端
├─ storage/
│  ├─ repository.h                # 数据仓库接口
│  ├─ json_repository.h/.cpp      # JSON 加载、保存、迁移
│  └─ settings_store.h/.cpp       # 窗口位置和用户设置
├─ ui/
│  ├─ ui_root.h/.cpp              # 按模式分发 UI
│  ├─ theme.h/.cpp                # 字体、颜色、圆角和透明度
│  ├─ home_view.h/.cpp            # 主界面
│  ├─ desktop_view.h/.cpp         # 桌面窗口
│  └─ components/                 # 树、标题栏、统计卡片等组件
├─ main.cpp
└─ test/
```

最终可执行目标应从 `MainUI` 更名为 `FocusToDo`。

## 5. 核心模块职责

### 5.1 Application

Application 是组合根，负责：

- 初始化日志、设置、窗口、渲染器、字体和数据仓库
- 驱动平台事件循环和 ImGui 帧循环
- 响应退出、最小化、设备丢失等生命周期事件
- 执行主界面与桌面窗口之间的模式切换
- 按安全顺序关闭并保存数据

Application 不实现具体 UI，也不包含任务统计规则。

### 5.2 AppState

AppState 保存运行期状态：

```cpp
enum class WindowMode { Home, Desktop };

struct AppState {
    WindowMode windowMode = WindowMode::Home;
    std::string selectedNodeId;
    std::string searchText;
    bool desktopAlwaysOnTop = false;
    bool desktopFolded = false;
    float windowOpacity = 1.0f;
};
```

业务数据与 UI 临时状态分离。Node 列表属于 Repository，弹窗开关、筛选条件等属于 AppState。

### 5.3 Domain Model

首期继续采用统一 Node 树模型：

```cpp
enum class TaskStatus { None, Todo, Doing, Review, Done };

struct Node {
    std::string id;
    std::optional<std::string> parentId;
    std::string title;
    std::vector<std::string> tags;
    TaskStatus status = TaskStatus::None;
    TimePoint createdAt;
    TimePoint updatedAt;
    std::optional<TimePoint> completedAt;
};
```

- `#project` 表示项目节点。
- `#task` 表示参与进度统计的任务节点。
- 普通 Node 用于笔记、资料、问题或树形结构，不计入项目完成率。
- 普通任务仅支持待办、完成两种状态；项目和复杂任务的状态由直接子任务自动汇总，此规则由 NodeService 处理，不能散落在 UI 中。

### 5.4 UI Layer

UI 使用即时模式渲染，但应保持组件边界：

- `UiRoot::render()` 根据 WindowMode 调用 HomeView 或 DesktopView。
- 自绘标题栏作为公共组件，负责拖动区、最小化、最大化和关闭按钮。
- UI 只产生命令，例如 `CreateNode`、`SetTaskStatus`、`SwitchWindowMode`。
- Service 执行命令后更新模型，下一帧 UI 自动反映最新状态。

禁止在 ImGui 按钮回调中直接调用文件 IO、Win32 或 GLFW API。

## 6. 跨平台窗口接口

UI 不得包含 `windows.h`、GLFW 头文件或调用平台 API。Application 通过统一接口管理窗口：

```cpp
enum class WindowMode { Home, Desktop };

struct WindowPlacement {
    int x;
    int y;
    int width;
    int height;
};

class IPlatformWindow {
public:
    virtual ~IPlatformWindow() = default;
    virtual bool create() = 0;
    virtual bool pollEvents() = 0;
    virtual void setMode(WindowMode mode) = 0;
    virtual void setAlwaysOnTop(bool enabled) = 0;
    virtual void setOpacity(float opacity) = 0;
    virtual void minimize() = 0;
    virtual void maximizeOrRestore() = 0;
    virtual void requestClose() = 0;
    virtual WindowPlacement placement() const = 0;
};
```

UI 点击“贴到桌面”时只产生 `SwitchWindowMode` 命令，由 Application 调用 `IPlatformWindow::setMode()`。具体系统行为由运行时选中的平台实现完成。

## 7. 无边框窗口方案

### 7.1 通用行为

所有平台都使用 ImGui 绘制标题栏和窗口按钮，并提供一致的交互语义：

- 标题栏空白区域拖动窗口。
- 窗口边缘调整尺寸。
- Home 模式可以最小化和最大化。
- Desktop 模式提供返回主界面、置顶、折叠和关闭。
- DPI 或显示缩放变化时重建字体并更新布局比例。

### 7.2 Windows 适配器

Win32Window 负责 Windows 消息和原生窗口行为：

- `WM_NCCALCSIZE`：移除非客户区。
- `WM_NCHITTEST`：实现窗口拖动和八方向缩放。
- `WM_GETMINMAXINFO`：正确处理最大化工作区，避免覆盖任务栏。
- `WM_DPICHANGED`：按显示器 DPI 更新窗口和字体缩放。
- `WM_SIZE`：调整 DXGI 缓冲区。
- `WM_CLOSE`：触发保存并安全退出。

Home 模式保留可调整大小、最小化和最大化能力；Desktop 模式关闭最大化，使用紧凑最小尺寸。

### 7.3 Linux 适配器

Linux 使用 GLFW 创建无边框窗口：

- `GLFW_DECORATED = GLFW_FALSE` 移除系统边框。
- `GLFW_RESIZABLE` 控制是否允许缩放。
- 使用 GLFW 窗口位置和尺寸 API 完成 Home/Desktop 模式转换。
- 透明和置顶行为取决于桌面环境及窗口合成器，能力检测失败时自动降级。
- UI 代码不直接调用 GLFW API。

### 7.4 自绘标题栏交互区域

标题栏需要明确划分：

- 空白区域：拖动窗口。
- 按钮和输入框：正常交互，不能触发拖动。
- Home 模式右侧：贴到桌面、最小化、最大化、关闭。
- Desktop 模式右侧：返回主界面、置顶、折叠、关闭。

窗口边缘至少保留 6～8 个物理像素的缩放命中区，并随 DPI 缩放。

## 8. 跨平台透明背景方案

### 8.1 统一渲染接口

IRenderer 支持带 alpha 的清屏颜色。UI 只设置主题和面板透明度，不关心交换链、帧缓冲或桌面合成器。

```cpp
class IRenderer {
public:
    virtual ~IRenderer() = default;
    virtual bool initialize(IPlatformWindow& window) = 0;
    virtual void beginFrame(const Color& clearColor) = 0;
    virtual void render(ImDrawData* drawData) = 0;
    virtual void present() = 0;
    virtual bool supportsTransparency() const = 0;
};
```

不支持透明时，Renderer 使用主题中的不透明回退背景，UI 不增加平台分支。

### 8.2 Windows 实现

Windows 首期采用 DirectComposition 实现真正的逐像素透明：

1. 创建 D3D11 设备。
2. 使用 `CreateSwapChainForComposition` 创建交换链。
3. 交换链使用 `DXGI_ALPHA_MODE_PREMULTIPLIED`。
4. 通过 DirectComposition Visual 将交换链绑定到 HWND。
5. 每帧用 `(0, 0, 0, 0)` 清空背景。
6. ImGui 面板按用户设置绘制不透明或半透明背景。

需要链接：

```cmake
target_link_libraries(FocusToDo PRIVATE
    d3d11
    dxgi
    dcomp
    dwmapi
)
```

仅将普通 HWND SwapChain 清成透明色不能稳定获得窗口透明效果；DirectComposition 应作为正式实现，`WS_EX_LAYERED` 或颜色键只作为兼容性降级方案。

### 8.3 Linux 实现

Linux 使用 GLFW 的透明帧缓冲能力：

```cpp
glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
```

OpenGL 每帧以透明色清屏，并通过 `glfwGetWindowAttrib(window, GLFW_TRANSPARENT_FRAMEBUFFER)` 检查实际支持情况。最终透明效果依赖 X11/Wayland 桌面合成器；不支持时回退为不透明背景。

### 8.4 透明度层级

透明配置分为三层：

- 窗口背景透明：由 Composition 交换链提供 alpha。
- 面板透明度：由 ImGui 主题颜色 alpha 控制。
- 控件内容：文字和交互控件保持足够对比度，不随背景完全消失。

建议默认值：

- Home 模式面板透明度：95%～100%。
- Desktop 模式面板透明度：75%～90%。
- 阴影或描边：用于透明背景下区分窗口边界。

### 8.5 点击穿透

首期不启用整窗点击穿透，因为桌面窗口需要操作任务。以后可增加“锁定桌面窗口”功能，由各平台适配器实现点击穿透，通过托盘菜单或快捷键解除。

## 9. 窗口模式切换实现

WindowStyleController 负责模式切换，推荐流程：

```text
保存当前模式的位置与尺寸
        ↓
暂停一帧渲染
        ↓
调用 IPlatformWindow 更新平台窗口属性
        ↓
恢复目标模式的位置与尺寸
        ↓
由平台适配器应用尺寸和样式
        ↓
切换 UiRoot 布局并恢复渲染
```

建议样式差异：

| 能力 | Home | Desktop |
|---|---:|---:|
| 任务栏显示 | 是 | 否（平台适配器处理） |
| 调整尺寸 | 是 | 可选 |
| 最大化 | 是 | 否 |
| 背景透明 | 可选 | 默认开启 |
| 始终置顶 | 否 | 用户开关 |
| 自绘标题栏 | 是 | 是 |

切换到 Desktop 时不要默认置顶。只有用户显式开启“始终置顶”，Application 才调用平台无关的 `setAlwaysOnTop(true)`。

## 10. 数据持久化

用户数据目录由平台适配器决定：

```text
Windows: %LOCALAPPDATA%/FocusToDo/
Linux:   $XDG_DATA_HOME/FocusToDo/
         或 ~/.local/share/FocusToDo/

FocusToDo/
├─ data.json
├─ settings.json
├─ logs/
└─ backups/
```

`data.json` 保存 Node 和时间线所需字段；`settings.json` 保存：

- 当前窗口模式
- Home 和 Desktop 各自的位置、尺寸
- Desktop 是否置顶、是否折叠
- 透明度和主题
- 最近选择的项目、筛选条件

保存流程采用“写临时文件 → 校验 → 原子替换”，避免程序异常退出时破坏主数据文件。加载失败时尝试最近备份，并记录错误日志。

## 11. 主循环与线程模型

首期使用单 UI 线程：

```text
处理平台窗口事件
    ↓
更新 Application / AppState
    ↓
构建 ImGui 帧
    ↓
渲染并 Present
    ↓
执行延迟保存
```

JSON 数据量较小时无需后台线程。后续若增加同步、附件或全文搜索，再通过任务队列加入工作线程；工作线程不得直接访问 ImGui 或任何平台窗口对象。

窗口被遮挡或最小化时降低渲染频率，Desktop 静止状态建议降到 10～15 FPS，有交互时恢复到 60 FPS，以减少 CPU/GPU 占用。

## 12. CMake 目标规划

不再把全部源文件通过全局 `GLOB_RECURSE` 混入每个测试目标，建议拆分为：

```cmake
add_library(focustodo_core STATIC ...)
add_library(focustodo_platform STATIC ...)
add_library(focustodo_ui STATIC ...)

add_executable(FocusToDo src/main.cpp)
target_link_libraries(FocusToDo PRIVATE
    focustodo_core
    focustodo_platform
    focustodo_ui
)
```

第三方 ImGui 核心源码单独构建为静态库，避免每个测试程序重复编译。平台后端和系统库按目标平台选择：

```cmake
if(WIN32)
    target_sources(focustodo_platform PRIVATE ${WINDOWS_PLATFORM_SOURCES})
    target_link_libraries(focustodo_platform PRIVATE d3d11 dxgi dcomp dwmapi)
else()
    target_sources(focustodo_platform PRIVATE ${LINUX_PLATFORM_SOURCES})
    target_link_libraries(focustodo_platform PRIVATE glfw OpenGL::GL)
endif()
```

## 13. 实施阶段

### 阶段一：窗口与渲染骨架

- 建立 Application、IPlatformWindow、IRenderer。
- UI 和业务模块只能依赖平台接口。
- 实现 Windows 的 Win32/DX11 适配器。
- 实现 Linux 的 GLFW/OpenGL 适配器。
- 在两个平台验证无边框、拖动、缩放和透明降级。
- 将可执行文件命名为 FocusToDo。

验收：同一套 UI 和业务代码可在 Windows、Linux 编译；平台差异只存在于 `platform/windows` 和 `platform/linux`。

### 阶段二：双模式 UI

- 实现 HomeView 和 DesktopView。
- 实现“贴到桌面”和“返回主界面”。
- 保存两种模式各自的窗口位置和尺寸。
- 实现独立的置顶、折叠和透明度设置。

验收：单窗口可在两种模式间反复切换，业务选择和状态不丢失。

### 阶段三：业务模型与存储

- 实现 Node、TaskStatus、NodeService。
- 实现项目统计和时间线。
- 实现 JSON Repository、设置保存和备份恢复。

验收：原型中的新增、删除、移动、状态流转、项目统计和重启恢复均可用。

### 阶段四：体验与稳定性

- 中文字体、DPI、多显示器和窗口边界测试。
- 降帧和功耗优化。
- 崩溃日志、数据恢复和异常提示。
- 打包图标、版本信息和发布目录。

## 14. 首期明确不做

- 不创建两个相互同步的主窗口和桌面窗口。
- 不依赖 WorkerW 等未公开 API 嵌入桌面。
- 不默认始终置顶。
- 不在 UI 代码中直接写 JSON。
- 不在 UI 或工作线程中调用具体平台窗口 API。
- 不在首期实现云同步和多人协作。
