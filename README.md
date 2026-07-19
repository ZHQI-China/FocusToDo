# FocusToDo

FocusToDo 是一款使用 C++17、Dear ImGui 和 DirectX 11 开发的轻量级 Windows 桌面任务管理工具。当前版本为 `v0719.1`。

## 主要功能

- 使用树形结构管理项目、任务和普通节点
- 自动统计项目进度、未完成及已完成任务数量
- 支持节点计时、暂停、继续、完成和清除计时
- 提供桌面小窗口、极简模式、窗口置顶及边缘停靠
- 支持标签、搜索、时间线归档及本地 JSON 持久化
- 限制程序只能运行一个实例

## 基本操作

- `Ctrl+N`：在根层或选中节点下新建任务
- `Ctrl+Z` / `Ctrl+Y`：撤销 / 重做
- `Delete`：删除选中节点
- 双击节点：修改节点名称
- 右键节点：添加子任务、管理计时、标签或删除节点
- 小窗口空白处右键：添加根节点

## 构建

需要 Visual Studio C++ Build Tools、Windows SDK、CMake、Ninja 和 vcpkg。第三方依赖放置在：

```text
3rd_parties/
├─ Imgui_dx11/
├─ nlohmann_json/
└─ spdlog/
```

在 Visual Studio x64 开发者命令行中执行：

```powershell
$env:SELF_VCPKG_ROOT = "你的 vcpkg 路径"
cmake --preset x64-release
cmake --build out/build/x64-release --target FocusToDo
```

生成的程序位于 `out/bin/release/FocusToDo.exe`。

## 数据

任务与设置保存在程序目录下的 `data/data.json` 和 `data/settings.json`。备份或迁移时请一并复制 `data` 目录。

