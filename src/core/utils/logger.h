#pragma once

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <vector>
#include <memory>

#define LogLevel(x) spdlog::set_level(spdlog::level::x)

#define LogTrace(...)	spdlog::trace(__VA_ARGS__)
#define LogInfo(...)	spdlog::info(__VA_ARGS__)
#define LogDebug(...)	spdlog::debug(__VA_ARGS__)
#define LogWarn(...)	spdlog::warn(__VA_ARGS__)
#define LogError(...)	spdlog::error(__VA_ARGS__)


//截取文件名称：windows: '\\'  Linux: '/'
#define __FILENAME__ (strrchr(__FILE__, '\\') ? (strrchr(__FILE__, '\\') + 1):__FILE__)

// 辅助宏：处理带位置的日志
#define LOG_WITH_LOCATION(level, ...) \
    spdlog::level("-[{}:{} | {}]- {}",__FILENAME__, __LINE__, __func__,fmt::format(__VA_ARGS__))

// 定义带位置的日志宏// L: location
#define LogTraceL(...) LOG_WITH_LOCATION(trace, __VA_ARGS__)
#define LogInfoL(...)  LOG_WITH_LOCATION(info, __VA_ARGS__)
#define LogDebugL(...) LOG_WITH_LOCATION(debug, __VA_ARGS__)
#define LogWarnL(...)  LOG_WITH_LOCATION(warn, __VA_ARGS__)
#define LogErrorL(...) LOG_WITH_LOCATION(error, __VA_ARGS__)

inline void InitLogger(const std::vector<spdlog::sink_ptr>& extra_sinks = {}) {
    // 1. 控制台输出
    auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    
    // 2. 文件输出 (顺便完成了写入日志文件的 TODO)
    auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("app_log.txt", true);
    
    std::vector<spdlog::sink_ptr> sinks {console_sink, file_sink};
    
    // 3. 允许注册外部自定义 sink (如 ImGui面板)
    sinks.insert(sinks.end(), extra_sinks.begin(), extra_sinks.end());

    // 初始化 multi-sink
    auto logger = std::make_shared<spdlog::logger>("LightSphere", sinks.begin(), sinks.end());
    spdlog::set_default_logger(logger);
    
    // 设置全局日志格式
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");
}