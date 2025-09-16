#ifndef VIDEO_RENDERER_NODE_H
#define VIDEO_RENDERER_NODE_H

#include "common.h"
#include "video_decode_node.h"
#include <android/native_window.h>
#include <memory>
#include <GLES2/gl2.h>
#include <EGL/egl.h>

// 视频渲染器节点
class VideoRenderNode
    : public NodeBase,
      public Port<VideoFrame>::DataSink,
      public std::enable_shared_from_this<VideoRenderNode> {
public:
  VideoRenderNode();
  ~VideoRenderNode() override;

  // 初始化渲染器
  bool init() override;

  // 开始渲染
  void start() override;

  // 停止渲染
  void stop() override;

  // 释放资源
  void release() override;

  // 设置渲染窗口
  void setNativeWindow(ANativeWindow *window);

  // 设置视频尺寸
  void setVideoSize(int width, int height);

  Port<VideoFrame> *getInputPort();

private:
  void onData(std::shared_ptr<VideoFrame> data) override;
  void processFrame(std::shared_ptr<VideoFrame> data);

private:
  ANativeWindow *nativeWindow; // Android本地窗口
  int videoWidth;              // 视频宽度
  int videoHeight;             // 视频高度

  // 输入端口
  Port<VideoFrame> inputPort;
  GLuint yTexture; // Y纹理
  GLuint uTexture; // U纹理
  GLuint vTexture; // V纹理

  // OpenGL ES相关成员
  EGLDisplay eglDisplay;       // EGL显示
  EGLSurface eglSurface;       // EGL表面
  EGLContext eglContext;       // EGL上下文
  GLuint program;              // OpenGL着色器程序
  GLuint vbo;                  // 顶点缓冲区对象
  
  // 初始化EGL
  bool initEGL();
  // 释放EGL资源
  void releaseEGL();
  // 创建着色器程序
  GLuint createShaderProgram(const char* vertexShaderSource, const char* fragmentShaderSource);
  // 创建着色器
  GLuint createShader(GLenum type, const char* source);
};

#endif // VIDEO_RENDERER_NODE_H