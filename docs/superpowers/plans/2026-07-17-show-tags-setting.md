# Show Tags Setting Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a persisted “显示 Tag” setting that defaults to enabled and hides only inline node-tree tags when disabled.

**Architecture:** Extend `AppState` with one boolean and persist it through the existing JSON settings repository. The settings modal edits the same state, and node-row rendering uses it only when composing visible tag text; tag data and management remain unchanged. Add an injectable repository data directory so persistence tests never touch real application data.

**Tech Stack:** C++17, Dear ImGui, nlohmann/json, CMake/Ninja, assert-based test executables

---

## File map

- Create `src/test/test03-settings.cpp`: verifies the default, round-trip persistence, and legacy settings behavior.
- Modify `src/test/CMakeLists.txt`: links the settings test with `json_repository.cpp`.
- Modify `src/core/app/app_state.h`: owns the new default-enabled setting.
- Modify `src/core/storage/json_repository.h`: provides a test-safe data-directory constructor.
- Modify `src/core/storage/json_repository.cpp`: loads and saves `showTags` and implements the constructor.
- Modify `src/core/ui/ui_root.cpp`: exposes the checkbox and gates inline tag text generation.

### Task 1: Specify and persist the setting

**Files:**
- Create: `src/test/test03-settings.cpp`
- Modify: `src/test/CMakeLists.txt`
- Modify: `src/core/app/app_state.h`
- Modify: `src/core/storage/json_repository.h`
- Modify: `src/core/storage/json_repository.cpp`

- [ ] **Step 1: Write the failing settings test**

Create `src/test/test03-settings.cpp`:

```cpp
#include "storage/json_repository.h"

#include <cassert>
#include <filesystem>
#include <fstream>

using namespace focustodo;

int main() {
    AppState defaults;
    assert(defaults.showTags);

    const std::filesystem::path test_directory =
        std::filesystem::temp_directory_path() / "focustodo-settings-test";
    std::error_code error;
    std::filesystem::remove_all(test_directory, error);

    JsonRepository repository(test_directory);
    AppState saved;
    saved.showTags = false;
    assert(repository.saveSettings(saved));

    AppState loaded;
    assert(repository.loadSettings(loaded));
    assert(!loaded.showTags);

    {
        std::ofstream legacy(test_directory / "settings.json", std::ios::trunc);
        legacy << R"({"version":1,"panelOpacityPercent":88})";
    }
    AppState legacy_loaded;
    assert(repository.loadSettings(legacy_loaded));
    assert(legacy_loaded.showTags);

    std::filesystem::remove_all(test_directory, error);
    return 0;
}
```

In `src/test/CMakeLists.txt`, extend the existing repository source condition:

```cmake
if(CPP_FILE_NAME STREQUAL "test02-node_status")
    target_sources(${CPP_FILE_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/core/service/node_service.cpp)
elseif(CPP_FILE_NAME STREQUAL "test03-settings")
    target_sources(${CPP_FILE_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/core/storage/json_repository.cpp)
endif()
```

- [ ] **Step 2: Run the test to verify RED**

Run:

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug --target test03-settings
```

Expected: compilation fails because `AppState::showTags` and the injectable `JsonRepository` constructor do not exist.

- [ ] **Step 3: Add the minimal state and repository implementation**

Add to `AppState` in `src/core/app/app_state.h`:

```cpp
bool showTags = true;
```

Add to `JsonRepository` in `src/core/storage/json_repository.h`:

```cpp
explicit JsonRepository(std::filesystem::path applicationDataDirectory);
```

Implement the constructors in `src/core/storage/json_repository.cpp`:

```cpp
JsonRepository::JsonRepository()
    : JsonRepository(ApplicationDataDirectory()) {}

JsonRepository::JsonRepository(std::filesystem::path applicationDataDirectory)
    : data_path_(applicationDataDirectory / "data.json"),
      settings_path_(applicationDataDirectory / "settings.json") {}
```

Load the setting after `showHoverHelp`:

```cpp
state.showTags = root.value("showTags", state.showTags);
```

Save it in the settings JSON object:

```cpp
{"showTags", state.showTags},
```

- [ ] **Step 4: Run the test to verify GREEN**

Run:

```powershell
cmake --build --preset x64-debug --target test03-settings
& './out/bin/test03-settings.exe'
```

Expected: build and executable both exit with code 0.

- [ ] **Step 5: Commit persisted-setting support**

```powershell
git add src/test/test03-settings.cpp src/test/CMakeLists.txt src/core/app/app_state.h src/core/storage/json_repository.h src/core/storage/json_repository.cpp
git commit -m "feat: persist Tag visibility setting"
```

### Task 2: Connect the setting to the UI

**Files:**
- Modify: `src/core/ui/ui_root.cpp`

- [ ] **Step 1: Add the settings checkbox**

Immediately before the existing hover-help checkbox in `UiRoot::renderSettings`, add:

```cpp
if (ImGui::Checkbox("显示 Tag", &state.showTags)) {
    actions.settingsChanged = true;
}
```

- [ ] **Step 2: Gate only inline Tag composition**

In `UiRoot::renderNodeTree`, wrap the existing tag-text loop without changing the context menu:

```cpp
std::string tag_text;
if (state.showTags) {
    for (const std::string& tag : node->tags) {
        if (IsInternalTag(tag)) continue;
        if (!tag_text.empty()) tag_text += "  ";
        tag_text += tag;
    }
}
```

When disabled, `tag_text` stays empty, so the existing width, clipping, and completed-title strike-through calculations automatically use the full row width.

- [ ] **Step 3: Build and run all non-interactive tests**

Run:

```powershell
cmake --build --preset x64-debug --target FocusToDo test02-node_status test03-settings
& './out/bin/test02-node_status.exe'
& './out/bin/test03-settings.exe'
```

Expected: build succeeds and both test executables exit with code 0.

- [ ] **Step 4: Inspect the scoped diff**

Run:

```powershell
git diff --check
git diff -- src/core/app/app_state.h src/core/storage/json_repository.h src/core/storage/json_repository.cpp src/core/ui/ui_root.cpp src/test/CMakeLists.txt src/test/test03-settings.cpp
```

Expected: no whitespace errors; the UI diff changes only the checkbox and inline Tag composition, leaving the right-click Tag menu untouched.

- [ ] **Step 5: Commit the UI behavior**

```powershell
git add src/core/ui/ui_root.cpp
git commit -m "feat: toggle inline Tag visibility"
```

