# “显示 Tag”设置设计

## 目标

在设置面板增加“显示 Tag”复选框，默认开启。关闭后，仅隐藏节点树每行右侧展示的自定义 Tag；Tag 数据和右键菜单中的标签管理功能保持不变。

## 状态与持久化

- 在 `AppState` 中增加布尔设置 `showTags`，默认值为 `true`。
- `JsonRepository` 使用 `showTags` 字段读写 `settings.json`。
- 加载旧版配置且字段缺失时，保留 `AppState` 的默认值 `true`，确保升级后仍显示 Tag。

## 界面行为

- 设置面板新增“显示 Tag”复选框。
- 切换复选框时标记 `settingsChanged`，沿用现有保存流程。
- 节点树仅在 `showTags` 为 `true` 时生成并绘制行内 Tag 文本。
- `showTags` 为 `false` 时，标题使用原本被 Tag 占用的宽度。
- 搜索、Tag 数据、右键标签菜单及添加/删除标签行为不受影响。

## 测试与验证

- 验证新状态默认显示 Tag。
- 验证 `showTags` 可写入并从设置文件恢复。
- 验证旧配置缺少 `showTags` 时默认开启。
- 构建项目并运行相关测试，确认没有回归。

