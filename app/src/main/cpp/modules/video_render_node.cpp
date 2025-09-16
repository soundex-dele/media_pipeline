#include "video_render_node.h"
#include "pipeline/logger.h"
#include <memory>
#include <string>

VideoRenderNode::VideoRenderNode() : NodeBase("VideoRenderNode"),
                                     inputPort(this, true, "VideoRendererNodeInput") {
    LOGD("VideoRenderNode constructor");
    nativeWindow = nullptr;
    videoWidth = 1280;
    videoHeight = 720;

    // 初始化OpenGL ES相关成员变量
    eglDisplay = EGL_NO_DISPLAY;
    eglSurface = EGL_NO_SURFACE;
    eglContext = EGL_NO_CONTEXT;
    program = 0;
    vbo = 0;
    
    // 初始化YUV纹理ID
    yTexture = 0;
    uTexture = 0;
    vTexture = 0;
}

VideoRenderNode::~VideoRenderNode() {
    LOGD("VideoRenderNode destructor");
    release();
}

bool VideoRenderNode::init() {
    LOGD("Initializing video renderer");
    // 初始化视频渲染器
    inputPort.setDataSink(this);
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
    LOGD("VideoRenderNode started");
    
    // 在EGL线程中初始化OpenGL ES环境和着色器程序
    std::function<void()> task = [this]() {
        if (!initEGL()) {
            LOGE("Failed to initialize EGL");
            return;
        }

        // 定义YUV渲染的顶点着色器源代码
        const char *vertexShaderSource =
                "attribute vec4 a_Position;\n"
                "attribute vec2 a_TexCoord;\n"
                "varying vec2 v_TexCoord;\n"
                "void main() {\n"
                "    gl_Position = a_Position;\n"
                "    v_TexCoord = a_TexCoord;\n"
                "}";

        // 定义YUV渲染的片段着色器源代码（YUV420P转RGB）
        const char *fragmentShaderSource =
                "precision mediump float;\n"
                "uniform sampler2D yTexture;\n"
                "uniform sampler2D uTexture;\n"
                "uniform sampler2D vTexture;\n"
                "varying vec2 v_TexCoord;\n"
                "void main() {\n"
                "    // 获取YUV分量\n"
                "    float y = texture2D(yTexture, v_TexCoord).r;\n"
                "    float u = texture2D(uTexture, v_TexCoord).r - 0.5;\n"
                "    float v = texture2D(vTexture, v_TexCoord).r - 0.5;\n"
                "    \n"
                "    // YUV转RGB转换公式\n"
                "    float r = y + 1.402 * v;\n"
                "    float g = y - 0.344 * u - 0.714 * v;\n"
                "    float b = y + 1.772 * u;\n"
                "    \n"
                "    // 输出RGB颜色\n"
                "    gl_FragColor = vec4(r, g, b, 1.0);\n"
                "}";

        // 创建着色器程序
        program = createShaderProgram(vertexShaderSource, fragmentShaderSource);
        if (program == 0) {
            LOGE("Failed to create shader program");
            return;
        }

        glUseProgram(program);

        // 获取位置和纹理坐标属性的位置
        GLint positionAttr = glGetAttribLocation(program, "a_Position");
        GLint texCoordAttr = glGetAttribLocation(program, "a_TexCoord");
        if (positionAttr == -1 || texCoordAttr == -1) {
            LOGE("Failed to get attribute locations");
            glDeleteProgram(program);
            program = 0;
            return;
        }

        // 定义全屏矩形的顶点数据（位置和纹理坐标）
        float vertices[] = {
                // 位置        // 纹理坐标
                1.0f,  1.0f,  1.0f, 1.0f,
                1.0f, -1.0f,  1.0f, 0.0f,
               -1.0f,  1.0f,  0.0f, 1.0f,
               -1.0f, -1.0f,  0.0f, 0.0f
        };

        // 创建顶点缓冲区对象
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

        // 设置属性指针
        glVertexAttribPointer(positionAttr, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(positionAttr);

        glVertexAttribPointer(texCoordAttr, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(texCoordAttr);

        // 创建YUV纹理
        glGenTextures(1, &yTexture);
        glGenTextures(1, &uTexture);
        glGenTextures(1, &vTexture);
    };
    task_queue_->postTask(task);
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

    // 删除YUV纹理
    if (yTexture) {
        glDeleteTextures(1, &yTexture);
        yTexture = 0;
    }
    if (uTexture) {
        glDeleteTextures(1, &uTexture);
        uTexture = 0;
    }
    if (vTexture) {
        glDeleteTextures(1, &vTexture);
        vTexture = 0;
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
    inputPort.setDataSink(nullptr);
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
        LOGD("Viewport updated to %dx%d", width, height);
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
    if (eglDisplay == EGL_NO_DISPLAY || program == 0) {
        LOGE("EGL or shader program not initialized");
        return;
    }
    // 首次初始化YUV纹理和着色器
    if (yTexture == 0) {
        glGenTextures(1, &yTexture);
        glGenTextures(1, &uTexture);
        glGenTextures(1, &vTexture);
    }
    // 顶点数据（全屏矩形，带纹理坐标）
    GLfloat vertices[] = {
        // 位置(x, y)   // 纹理坐标(u, v)
        -1.0f, -1.0f,   0.0f, 1.0f,
         1.0f, -1.0f,   1.0f, 1.0f,
        -1.0f,  1.0f,   0.0f, 0.0f,
         1.0f,  1.0f,   1.0f, 0.0f
    };
    // 创建VBO
    GLuint vbo_local = 0;
    glGenBuffers(1, &vbo_local);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_local);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    // 使用着色器程序
    glUseProgram(program);
    // 设置顶点属性
    GLint posLoc = glGetAttribLocation(program, "a_Position");
    GLint texLoc = glGetAttribLocation(program, "a_TexCoord");
    glEnableVertexAttribArray(posLoc);
    glEnableVertexAttribArray(texLoc);
    glVertexAttribPointer(posLoc, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)0);
    glVertexAttribPointer(texLoc, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)(2 * sizeof(GLfloat)));
    // 清屏
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    // 拆分YUV数据
    int w = data->width;
    int h = data->height;
    uint8_t* yData = data->data;
    uint8_t* uData = yData + w * h;
    uint8_t* vData = uData + (w * h) / 4;
    // 上传Y分量
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, yTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, w, h, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, yData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glUniform1i(glGetUniformLocation(program, "yTexture"), 0);
    // 上传U分量
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, w/2, h/2, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, uData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glUniform1i(glGetUniformLocation(program, "uTexture"), 1);
    // 上传V分量
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, vTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, w/2, h/2, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, vData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glUniform1i(glGetUniformLocation(program, "vTexture"), 2);
    // 绘制全屏矩形
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    // 禁用属性
    glDisableVertexAttribArray(posLoc);
    glDisableVertexAttribArray(texLoc);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDeleteBuffers(1, &vbo_local);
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
