#include "app/application.h"

#ifdef _WIN32
#include "platform/windows/resource.h"
#include <windows.h>

namespace {

constexpr wchar_t kSingleInstanceMutexName[] =
    L"Local\\FocusToDo.SingleInstance.8D2C9E22-46C0-4AE4-A639-3C63F30B92D2";
constexpr wchar_t kNoticeWindowClassName[] =
    L"FocusToDo.AlreadyRunningNotice";
constexpr UINT_PTR kNoticeTimerId = 1;
constexpr UINT kNoticeDurationMilliseconds = 2000;

LRESULT CALLBACK NoticeWindowProc(
    HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        SetTimer(
            window, kNoticeTimerId,
            kNoticeDurationMilliseconds, nullptr);
        return 0;
    case WM_TIMER:
        if (wParam == kNoticeTimerId) {
            KillTimer(window, kNoticeTimerId);
            DestroyWindow(window);
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(
            window, message, wParam, lParam);
    }
}

void ShowAlreadyRunningNotice(HINSTANCE instance) {
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = NoticeWindowProc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
    window_class.hIcon = LoadIconW(
        instance, MAKEINTRESOURCEW(IDI_FOCUSTODO));
    window_class.hbrBackground =
        reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    window_class.lpszClassName = kNoticeWindowClassName;
    if (RegisterClassW(&window_class) == 0) {
        return;
    }

    constexpr int kWindowWidth = 380;
    constexpr int kWindowHeight = 130;
    RECT work_area{};
    SystemParametersInfoW(
        SPI_GETWORKAREA, 0, &work_area, 0);
    const int x =
        work_area.left +
        (work_area.right - work_area.left - kWindowWidth) / 2;
    const int y =
        work_area.top +
        (work_area.bottom - work_area.top - kWindowHeight) / 2;

    HWND window = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kNoticeWindowClassName, L"FocusToDo",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, kWindowWidth, kWindowHeight,
        nullptr, nullptr, instance, nullptr);
    if (window == nullptr) {
        UnregisterClassW(kNoticeWindowClassName, instance);
        return;
    }

    HWND message = CreateWindowExW(
        0, L"STATIC",
        L"FocusToDo 已经在运行。\r\n此提示将在 2 秒后自动关闭。",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        20, 24, kWindowWidth - 40, 52,
        window, nullptr, instance, nullptr);
    if (message != nullptr) {
        SendMessageW(
            message, WM_SETFONT,
            reinterpret_cast<WPARAM>(
                GetStockObject(DEFAULT_GUI_FONT)),
            TRUE);
    }

    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
    SetForegroundWindow(window);

    MSG window_message{};
    while (GetMessageW(&window_message, nullptr, 0, 0) > 0) {
        TranslateMessage(&window_message);
        DispatchMessageW(&window_message);
    }
    UnregisterClassW(kNoticeWindowClassName, instance);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    HANDLE single_instance = CreateMutexW(
        nullptr, FALSE, kSingleInstanceMutexName);
    if (single_instance != nullptr &&
        GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(single_instance);
        ShowAlreadyRunningNotice(instance);
        return 0;
    }

    focustodo::Application application;
    const int result = application.run();
    if (single_instance != nullptr) {
        CloseHandle(single_instance);
    }
    return result;
}
#else
int main() {
    focustodo::Application application;
    return application.run();
}
#endif
