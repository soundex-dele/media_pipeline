#include "video_render_node.h"
#include "pipeline/logger.h"
#include <memory>
#include <string>

VideoRenderNode::VideoRenderNode() : NodeBase("VideoRenderNode"),
                                     inputPort(this, true, "VideoRendererNodeInput") {
    LOGD("VideoRenderNode constructor");
    nativeWindow = nullptr;
    videoWidth = 1920;
    videoHeight = 1080;

    // 初始化OpenGL ES相关成员变量
    eglDisplay = EGL_NO_DISPLAY;
    eglSurface = EGL_NO_SURFACE;
    eglContext = EGL_NO_CONTEXT;
    program = 0;
    vbo = 0;
}

VideoRenderNode::~VideoRenderNode() {
    LOGD("VideoRenderNode destructor");
    release();
    inputPort.setDataSink(nullptr);
}

bool VideoRenderNode::init() {
    LOGD("Initializing video renderer");
    // 初始化视频渲染器
    inputPort.setDataSink(shared_from_this());
    return true;
}

bool VideoRenderNode::initEGL() {
    if (!nativeWindow) {
        LOGE("Native window is null");
        return false;
    }

    // 获取EGL显示
    eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (eglDisplay == EGL_NO_DISPLAY) {
        LOGE("Failed to get EGL display");
        return false;
    }

    // 初始化EGL
    EGLint majorVersion, minorVersion;
    if (!eglInitialize(eglDisplay, &majorVersion, &minorVersion)) {
        LOGE("Failed to initialize EGL");
        return false;
    }

    // 配置EGL
    EGLint configAttribs[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8,
            EGL_GREEN_SIZE, 8,
            EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, 8,
            EGL_NONE
    };

    EGLint numConfigs;
    EGLConfig config;
    if (!eglChooseConfig(eglDisplay, configAttribs, &config, 1, &numConfigs)) {
        LOGE("Failed to choose EGL config");
        return false;
    }

    // 创建EGL表面
    eglSurface = eglCreateWindowSurface(eglDisplay, config, nativeWindow, nullptr);
    if (eglSurface == EGL_NO_SURFACE) {
        LOGE("Failed to create EGL surface");
        return false;
    }

    // 配置EGL上下文属性
    EGLint contextAttribs[] = {
            EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL_NONE
    };

    // 创建EGL上下文
    eglContext = eglCreateContext(eglDisplay, config, EGL_NO_CONTEXT, contextAttribs);
    if (eglContext == EGL_NO_CONTEXT) {
        LOGE("Failed to create EGL context");
        return false;
    }

    // 绑定EGL上下文和表面
    if (!eglMakeCurrent(eglDisplay, eglSurface, eglSurface, eglContext)) {
        LOGE("Failed to make EGL context current");
        return false;
    }

    LOGD("EGL initialized successfully");
    return true;
}

void VideoRenderNode::start() {
    LOGD("Starting video renderer");
    task_queue_->postTask([this]() {
        // 初始化EGL
        if (nativeWindow && !initEGL()) {
            LOGE("Failed to initialize EGL");
            return;
        }

        // 设置视口
        if (videoWidth > 0 && videoHeight > 0) {
            glViewport(0, 0, videoWidth, videoHeight);
        }

        // 定义三角形的顶点数据（位置和颜色）
        // 每个顶点包含3个位置坐标和3个颜色坐标（RGB）
        float triangleVertices[] = {
                // 位置        // 颜色
                0.0f, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f,  // 顶部（红色）
                -0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f,  // 左下角（绿色）
                0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 1.0f   // 右下角（蓝色）
        };

        // 创建顶点缓冲区对象
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(triangleVertices), triangleVertices, GL_STATIC_DRAW);

        // 定义顶点着色器源代码
        const char *vertexShaderSource =
                "attribute vec4 a_Position;\n"
                "attribute vec4 a_Color;\n"
                "varying vec4 v_Color;\n"
                "void main() {\n"
                "    gl_Position = a_Position;\n"
                "    v_Color = a_Color;\n"
                "}";

        // 定义片段着色器源代码
        const char *fragmentShaderSource =
                "precision mediump float;\n"
                "varying vec4 v_Color;\n"
                "void main() {\n"
                "    gl_FragColor = v_Color;\n"
                "}";

        // 创建着色器程序
        program = createShaderProgram(vertexShaderSource, fragmentShaderSource);
        if (program == 0) {
            LOGE("Failed to create shader program");
            return;
        }

        // 使用着色器程序
        glUseProgram(program);

    });

    LOGD("Video renderer started successfully");
}

void VideoRenderNode::stop() {
    LOGD("Stopping video renderer");
    // 停止渲染线程
}

void VideoRenderNode::releaseEGL() {
    LOGD("Releasing EGL resources");

    // 删除着色器程序
    if (program) {
        glDeleteProgram(program);
        program = 0;
    }

    // 删除顶点缓冲区对象
    if (vbo) {
        glDeleteBuffers(1, &vbo);
        vbo = 0;
    }

    // 释放EGL上下文和表面
    if (eglDisplay != EGL_NO_DISPLAY) {
        // 解除当前上下文绑定
        eglMakeCurrent(eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);

        // 销毁表面
        if (eglSurface != EGL_NO_SURFACE) {
            eglDestroySurface(eglDisplay, eglSurface);
            eglSurface = EGL_NO_SURFACE;
        }

        // 销毁上下文
        if (eglContext != EGL_NO_CONTEXT) {
            eglDestroyContext(eglDisplay, eglContext);
            eglContext = EGL_NO_CONTEXT;
        }

        // 终止EGL连接
        eglTerminate(eglDisplay);
        eglDisplay = EGL_NO_DISPLAY;
    }

    LOGD("EGL resources released successfully");
}

void VideoRenderNode::release() {
    LOGD("Releasing video renderer resources");
    // 释放EGL资源
    releaseEGL();

    // 释放其他资源
    nativeWindow = nullptr;
    videoWidth = 0;
    videoHeight = 0;
}

void VideoRenderNode::setNativeWindow(ANativeWindow *window) {
    LOGD("Setting native window");
    nativeWindow = window;

    // 如果已经知道视频尺寸，设置窗口尺寸
    if (nativeWindow && videoWidth > 0 && videoHeight > 0) {
        setVideoSize(videoWidth, videoHeight);
    }
}

GLuint VideoRenderNode::createShader(GLenum type, const char *source) {
    // 创建着色器对象
    GLuint shader = glCreateShader(type);
    if (shader == 0) {
        LOGE("Failed to create shader");
        return 0;
    }

    // 设置着色器源代码
    glShaderSource(shader, 1, &source, nullptr);

    // 编译着色器
    glCompileShader(shader);

    // 检查编译是否成功
    GLint compiled;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint infoLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &infoLen);
        if (infoLen > 1) {
            char *infoLog = (char *) malloc(sizeof(char) * infoLen);
            glGetShaderInfoLog(shader, infoLen, nullptr, infoLog);
            LOGE("Error compiling shader: %s", infoLog);
            free(infoLog);
        }
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

GLuint VideoRenderNode::createShaderProgram(const char *vertexShaderSource,
                                            const char *fragmentShaderSource) {
    // 创建顶点着色器
    GLuint vertexShader = createShader(GL_VERTEX_SHADER, vertexShaderSource);
    if (vertexShader == 0) {
        return 0;
    }

    // 创建片段着色器
    GLuint fragmentShader = createShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    if (fragmentShader == 0) {
        glDeleteShader(vertexShader);
        return 0;
    }

    // 创建着色器程序
    GLuint program = glCreateProgram();
    if (program == 0) {
        LOGE("Failed to create shader program");
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return 0;
    }

    // 附加着色器到程序
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    // 链接程序
    glLinkProgram(program);

    // 检查链接是否成功
    GLint linked;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint infoLen = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infoLen);
        if (infoLen > 1) {
            char *infoLog = (char *) malloc(sizeof(char) * infoLen);
            glGetProgramInfoLog(program, infoLen, nullptr, infoLog);
            LOGE("Error linking program: %s", infoLog);
            free(infoLog);
        }
        glDeleteProgram(program);
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return 0;
    }

    // 着色器已经链接到程序，可以删除了
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

void VideoRenderNode::setVideoSize(int width, int height) {
    LOGD("Setting video size: %dx%d", width, height);
    videoWidth = width;
    videoHeight = height;

    // 设置窗口尺寸
    if (nativeWindow) {
        int result = ANativeWindow_setBuffersGeometry(nativeWindow, width, height,
                                                      WINDOW_FORMAT_RGBA_8888);
        if (result < 0) {
            LOGE("Failed to set buffer geometry: %d", result);
        } else {
            LOGD("Buffer geometry set successfully");
        }
    }

    // 如果EGL已经初始化，更新视口
    if (eglDisplay != EGL_NO_DISPLAY) {
        glViewport(0, 0, width, height);
    }
}

void VideoRenderNode::onData(std::shared_ptr<VideoFrame> data) {
    LOGD("Received video frame: %p", data.get());
    task_queue_->postTask([this, data](){
        processFrame(data);
    });
}

void VideoRenderNode::processFrame(std::shared_ptr<VideoFrame> data) {
    // 检查EGL和着色器程序是否已经初始化
    if (eglDisplay == EGL_NO_DISPLAY || program == 0 || vbo == 0) {
        LOGE("EGL or shader program not initialized");
        return;
    }

    // 使用着色器程序
    glUseProgram(program);

    // 绑定顶点缓冲区
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // 获取着色器属性位置
    GLint positionHandle = glGetAttribLocation(program, "a_Position");
    GLint colorHandle = glGetAttribLocation(program, "a_Color");

    // 启用属性
    glEnableVertexAttribArray(positionHandle);
    glEnableVertexAttribArray(colorHandle);

    // 设置顶点属性指针
    // 每个顶点有6个float值（3个位置，3个颜色），每个float占4字节
    int stride = 6 * sizeof(float);

    // 设置位置属性（偏移量为0）
    glVertexAttribPointer(positionHandle, 3, GL_FLOAT, GL_FALSE, stride, (void *) 0);

    // 设置颜色属性（偏移量为3个float，即12字节）
    glVertexAttribPointer(colorHandle, 3, GL_FLOAT, GL_FALSE, stride, (void *) (3 * sizeof(float)));

    // 清屏（黑色背景）
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // 绘制三角形（3个顶点）
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 禁用属性
    glDisableVertexAttribArray(positionHandle);
    glDisableVertexAttribArray(colorHandle);

    // 解绑缓冲区
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // 交换缓冲区，显示渲染结果
    if (!eglSwapBuffers(eglDisplay, eglSurface)) {
        LOGE("Failed to swap EGL buffers");
        EGLint error = eglGetError();
        if (error == EGL_CONTEXT_LOST) {
            LOGE("EGL context lost, need to reinitialize");
            releaseEGL();
            initEGL();
        }
    }
}

Port<VideoFrame> *VideoRenderNode::getInputPort() {
    return &inputPort;
}
