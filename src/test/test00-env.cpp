/*测试内容
1.spdlog:utils/logger.h
2.json
*/
#include "device.h"
DEFINE_IMGUI_DEVICE_OBJECTS();
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include <utils/logger.h>
#include <exception>
#include <string>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
	HWND window, UINT message, WPARAM w_param, LPARAM l_param);
#endif
using namespace std;

#ifdef _WIN32
namespace {

void CreateRenderTarget() {
	ID3D11Texture2D* back_buffer = nullptr;
	g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
	if (back_buffer != nullptr) {
		g_pd3dDevice->CreateRenderTargetView(back_buffer, nullptr, &g_mainRenderTargetView);
		back_buffer->Release();
	}
}

void CleanupRenderTarget() {
	if (g_mainRenderTargetView != nullptr) {
		g_mainRenderTargetView->Release();
		g_mainRenderTargetView = nullptr;
	}
}

bool CreateDeviceD3D(HWND window) {
	DXGI_SWAP_CHAIN_DESC swap_chain_desc{};
	swap_chain_desc.BufferCount = 2;
	swap_chain_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swap_chain_desc.OutputWindow = window;
	swap_chain_desc.SampleDesc.Count = 1;
	swap_chain_desc.Windowed = TRUE;
	swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	constexpr D3D_FEATURE_LEVEL feature_levels[] = {
		D3D_FEATURE_LEVEL_11_0,
		D3D_FEATURE_LEVEL_10_0,
	};
	D3D_FEATURE_LEVEL feature_level{};
	HRESULT result = D3D11CreateDeviceAndSwapChain(
		nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
		feature_levels, ARRAYSIZE(feature_levels), D3D11_SDK_VERSION,
		&swap_chain_desc, &g_pSwapChain, &g_pd3dDevice,
		&feature_level, &g_pd3dDeviceContext);

	if (result == DXGI_ERROR_UNSUPPORTED) {
		result = D3D11CreateDeviceAndSwapChain(
			nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
			feature_levels, ARRAYSIZE(feature_levels), D3D11_SDK_VERSION,
			&swap_chain_desc, &g_pSwapChain, &g_pd3dDevice,
			&feature_level, &g_pd3dDeviceContext);
	}
	if (FAILED(result)) {
		return false;
	}

	CreateRenderTarget();
	return g_mainRenderTargetView != nullptr;
}

void CleanupDeviceD3D() {
	CleanupRenderTarget();
	if (g_pSwapChain != nullptr) {
		g_pSwapChain->Release();
		g_pSwapChain = nullptr;
	}
	if (g_pd3dDeviceContext != nullptr) {
		g_pd3dDeviceContext->Release();
		g_pd3dDeviceContext = nullptr;
	}
	if (g_pd3dDevice != nullptr) {
		g_pd3dDevice->Release();
		g_pd3dDevice = nullptr;
	}
}

LRESULT WINAPI ImGuiTestWndProc(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
	if (ImGui_ImplWin32_WndProcHandler(window, message, w_param, l_param)) {
		return true;
	}

	switch (message) {
	case WM_SIZE:
		if (g_pd3dDevice != nullptr && w_param != SIZE_MINIMIZED) {
			CleanupRenderTarget();
			g_pSwapChain->ResizeBuffers(0, LOWORD(l_param), HIWORD(l_param),
				DXGI_FORMAT_UNKNOWN, 0);
			CreateRenderTarget();
		}
		return 0;
	case WM_SYSCOMMAND:
		if ((w_param & 0xfff0) == SC_KEYMENU) {
			return 0;
		}
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	default:
		break;
	}
	return DefWindowProcW(window, message, w_param, l_param);
}

} // namespace
#endif

void test_imgui() {
#ifdef _WIN32
	const HINSTANCE instance = GetModuleHandleW(nullptr);
	const wchar_t* class_name = L"FocusToDo.ImGuiTest";

	WNDCLASSEXW window_class{};
	window_class.cbSize = sizeof(window_class);
	window_class.style = CS_CLASSDC;
	window_class.lpfnWndProc = ImGuiTestWndProc;
	window_class.hInstance = instance;
	window_class.lpszClassName = class_name;
	RegisterClassExW(&window_class);

	HWND window = CreateWindowW(class_name, L"FocusToDo - ImGui 测试",
		WS_OVERLAPPEDWINDOW, 100, 100, 900, 600,
		nullptr, nullptr, instance, nullptr);
	if (window == nullptr || !CreateDeviceD3D(window)) {
		LogError("ImGui 测试窗口或 DirectX 11 设备创建失败");
		CleanupDeviceD3D();
		if (window != nullptr) {
			DestroyWindow(window);
		}
		UnregisterClassW(class_name, instance);
		return;
	}

	ShowWindow(window, SW_SHOWDEFAULT);
	UpdateWindow(window);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	io.IniFilename = nullptr;

	// 默认字体不包含中文，测试时加载 Windows 自带的微软雅黑字体。
	if (io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc", 20.0f, nullptr,
		io.Fonts->GetGlyphRangesChineseSimplifiedCommon()) == nullptr) {
		LogWarn("微软雅黑字体加载失败，ImGui 中文可能无法显示");
	}

	ImGui::StyleColorsDark();
	ImGui_ImplWin32_Init(window);
	ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

	bool done = false;
	bool show_demo_window = false;
	int click_count = 0;
	float progress = 0.35f;
	ImVec4 clear_color(0.10f, 0.12f, 0.16f, 1.0f);

	while (!done) {
		MSG message;
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&message);
			DispatchMessageW(&message);
			if (message.message == WM_QUIT) {
				done = true;
			}
		}
		if (done) {
			break;
		}

		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();

		ImGui::SetNextWindowSize(ImVec2(520.0f, 320.0f), ImGuiCond_FirstUseEver);
		ImGui::Begin("ImGui 环境测试");
		ImGui::TextUnformatted("中文显示正常：专注待办事项");
		ImGui::Separator();
		ImGui::Checkbox("显示 ImGui 示例窗口", &show_demo_window);
		if (ImGui::Button("点击测试")) {
			++click_count;
		}
		ImGui::SameLine();
		ImGui::Text("已点击 %d 次", click_count);
		ImGui::SliderFloat("进度", &progress, 0.0f, 1.0f, "%.0f%%");
		ImGui::ColorEdit3("背景颜色", reinterpret_cast<float*>(&clear_color));
		ImGui::Text("帧率：%.1f FPS", io.Framerate);
		ImGui::End();

		if (show_demo_window) {
			ImGui::ShowDemoWindow(&show_demo_window);
		}

		ImGui::Render();
		const float color[4] = {
			clear_color.x * clear_color.w,
			clear_color.y * clear_color.w,
			clear_color.z * clear_color.w,
			clear_color.w,
		};
		g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
		g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, color);
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
		g_pSwapChain->Present(1, 0);
	}

	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	CleanupDeviceD3D();
	DestroyWindow(window);
	UnregisterClassW(class_name, instance);
#else
	LogWarn("test_imgui 当前仅实现了 Windows DirectX 11 后端");
#endif
}

namespace {

void InitConsoleEncoding() {
#ifdef _WIN32
	// 源码和 spdlog 均使用 UTF-8；同步 Windows 控制台代码页，避免中文被按 GBK 解码。
	SetConsoleOutputCP(CP_UTF8);
#endif
}

} // namespace

void test_logger() {

	spdlog::set_level(spdlog::level::trace);

	LogTrace("{}", "trace text");
	LogInfo("数字：{}  {}  {}  {}", true, 1, 1.2f, 2.3);

	int i = 1;
	float j = 1.2f;
	double k = 1.23;

	LogDebug("精度：--{}--{:.2f}--{:.8f}--", i, j, k);
	LogWarn("字符串：{} {}", "c_str: 中文", std::string("std::string(中文)"));
	LogError("换序：{0} {2} {1}", "step1", "step2", "step3");

	LogInfo("\n");
	LogInfo("-------------Loction test-------------");
	LogDebugL("L精度：--{}--{:.2f}--{:.8f}--", i, j, k);
	LogWarnL("L字符串：{} {}", "c_str: 中文", std::string("std::string(中文)"));
	LogErrorL("L换序：{0} {2} {1}", "step1", "step2", "step3");

}


#include <nlohmann/json.hpp>
void test_json() {
	// 从文件读取
	/*#include <fstream>
	std::ifstream f("example.json");
	json data = json::parse(f);*/
	nlohmann::json j;
	j["window"]["title"] = "2DEngine";
	j["window"]["width"] = 1280;
	j["window"]["height"] = 720;
	j["window"]["resizable"] = true;

	j["graphics"]["vsync"] = true;

	j["performance"]["target_fps"] = 144;

	LogInfo("\n\nj.size() = {}", j.size());
	std::string title = j["window"]["title"];
	LogInfo("title0 = {}", title);
	LogInfo("title1 = {}", j.at("window").at("title").get<std::string>());
	LogInfo("是否包含\"window\": {}", j.contains("window"));
	LogInfo("是否包含\"window1\": {}", j.contains("window1"));
}

int main(int argc, char *argv[])
{
	InitConsoleEncoding();
	std::cout << "测试环境：hello AutoDetectCrack system!\n";
	test_logger();
	test_json();
	test_imgui();
}
