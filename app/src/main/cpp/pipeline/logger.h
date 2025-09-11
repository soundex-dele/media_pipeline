#ifndef LOGGER_H
#define LOGGER_H

#include <android/log.h>

// 定义日志标签
#ifndef TAG
#define TAG "VideoPlayer"
#endif

// 调试日志
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TAG, __VA_ARGS__)
// 信息日志
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
// 警告日志
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, TAG, __VA_ARGS__)
// 错误日志
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)
// 致命错误日志
#define LOGF(...) __android_log_print(ANDROID_LOG_FATAL, TAG, __VA_ARGS__)

// 可以为特定模块重新定义TAG
#define MODULE_TAG(module_name) static const char* const TAG = module_name;

#endif // LOGGER_H