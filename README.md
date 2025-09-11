# VideoPlayer

这是一个基于 Android Studio 的视频播放器项目，包含 Java/Kotlin 和 C++ (通过 CMake) 的混合开发。

## 项目结构

- `app/src/main/java/`：应用主代码（Java/Kotlin）。
- `app/src/main/cpp/`：C++ 源码，包含 `native-lib.cpp`、`media_pipeline/media_pipeline.cpp`、`player/video_player.cpp` 等。
- `app/src/main/cpp/CMakeLists.txt`：CMake 构建脚本，配置 native 库编译。
- `app/src/main/res/`：资源文件（布局、图片等）。
- `build.gradle`、`settings.gradle`：Gradle 构建配置。

## 构建与运行

1. 使用 Android Studio 打开项目。
2. 连接 Android 设备或启动模拟器。
3. 点击“运行”按钮或使用 Gradle 构建任务。

## Native 代码说明

- C++ 代码通过 CMake 构建为动态库。
- 主要源文件：
  - `native-lib.cpp`：JNI 入口。
  - `media_pipeline/media_pipeline.cpp`：媒体处理相关。
  - `player/video_player.cpp`：视频播放核心。
- 头文件路径已在 CMakeLists.txt 中配置。

## 依赖

- Android SDK
- NDK
- CMake >= 3.22.1

## 参考

- [Android 官方文档](https://developer.android.com/studio/projects/add-native-code.html)
- [NDK Samples](https://github.com/android/ndk-samples)

---
如需更多帮助，请查阅上述参考链接或联系项目维护者。
