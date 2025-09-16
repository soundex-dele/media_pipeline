#include <jni.h>
#include <string>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include "media_pipeline/media_pipeline.h"
#include "player/video_player.h"
#include "modules/video_capture_node.h"
#include "modules/video_decode_node.h"
#include "modules/video_render_node.h"
#include "modules/yuv_dump_node.h"
#include "pipeline/logger.h"
#include "encoded_frame_dump_node.h"

// 函数声明
jint JNI_OnLoad(JavaVM* vm, void* reserved);
extern "C" JNIEXPORT jstring JNICALL stringFromJNI(JNIEnv* env, jobject);
extern "C" JNIEXPORT void JNICALL initVideoPlayer(JNIEnv* env, jobject);
extern "C" JNIEXPORT jboolean JNICALL openVideoNative(JNIEnv* env, jobject, jstring path);
extern "C" JNIEXPORT void JNICALL playVideoNative(JNIEnv* env, jobject);
extern "C" JNIEXPORT void JNICALL pauseVideoNative(JNIEnv* env, jobject);
extern "C" JNIEXPORT void JNICALL stopVideoNative(JNIEnv* env, jobject);
extern "C" JNIEXPORT void JNICALL seekToNative(JNIEnv* env, jobject, jint position);
extern "C" JNIEXPORT jint JNICALL getPositionNative(JNIEnv* env, jobject);
extern "C" JNIEXPORT jint JNICALL getDurationNative(JNIEnv* env, jobject);
extern "C" JNIEXPORT void JNICALL setSurfaceNative(JNIEnv* env, jobject, jobject surface);
extern "C" JNIEXPORT void JNICALL updateSurfaceSizeNative(JNIEnv* env, jobject, jint width, jint height);
extern "C" JNIEXPORT void JNICALL releaseSurfaceNative(JNIEnv* env, jobject);
extern "C" JNIEXPORT void JNICALL releaseVideoPlayerNative(JNIEnv* env, jobject);

// 全局变量
static VideoPlayer* g_videoPlayer = nullptr;
static ANativeWindow* g_nativeWindow = nullptr;
static MediaPipeline* g_mediaPipeline = nullptr;
static std::shared_ptr<VideoCaptureNode> g_videoCaptureNode = nullptr;
static std::shared_ptr<VideoDecodeNode> g_videoDecoderNode = nullptr;
static std::shared_ptr<VideoRenderNode> g_videoRendererNode = nullptr;
static std::shared_ptr<YUVDumpNode> g_yuvDumpNode = nullptr;
static std::shared_ptr<EncodedFrameDumpNode> g_encodedDumpNode = nullptr;

// JNI方法注册表
static JNINativeMethod g_methods[] = {
    {"stringFromJNI", "()Ljava/lang/String;", (void*)stringFromJNI},
    {"initVideoPlayer", "()V", (void*)initVideoPlayer},
    {"openVideoNative", "(Ljava/lang/String;)Z", (void*)openVideoNative},
    {"playVideoNative", "()V", (void*)playVideoNative},
    {"pauseVideoNative", "()V", (void*)pauseVideoNative},
    {"stopVideoNative", "()V", (void*)stopVideoNative},
    {"seekToNative", "(I)V", (void*)seekToNative},
    {"getPositionNative", "()I", (void*)getPositionNative},
    {"getDurationNative", "()I", (void*)getDurationNative},
    {"setSurfaceNative", "(Ljava/lang/Object;)V", (void*)setSurfaceNative},
    {"updateSurfaceSizeNative", "(II)V", (void*)updateSurfaceSizeNative},
    {"releaseSurfaceNative", "()V", (void*)releaseSurfaceNative},
    {"releaseVideoPlayerNative", "()V", (void*)releaseVideoPlayerNative},
};

// JNI_OnLoad方法，用于注册JNI方法
jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        LOGE("Failed to get JNIEnv");
        return JNI_ERR;
    }

    jclass clazz = env->FindClass("com/example/videoplayer/VideoPlayerJni");
    if (clazz == nullptr) {
        LOGE("Failed to find class");
        return JNI_ERR;
    }

    if (env->RegisterNatives(clazz, g_methods, sizeof(g_methods) / sizeof(g_methods[0])) < 0) {
        LOGE("Failed to register natives");
        return JNI_ERR;
    }

    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT jstring JNICALL
stringFromJNI(
        JNIEnv* env,
        jobject /* this */) {
    std::string hello = "Hello from C++ Video Player";
    return env->NewStringUTF(hello.c_str());
}

extern "C" JNIEXPORT void JNICALL
initVideoPlayer(
        JNIEnv* env,
        jobject /* this */) {
    LOGD("Initializing video player");
    // 创建视频播放器实例
    if (g_videoPlayer == nullptr) {
        g_videoPlayer = new VideoPlayer();
    }
}

extern "C" JNIEXPORT jboolean JNICALL
openVideoNative(
        JNIEnv* env,
        jobject /* this */,
        jstring path) {
    if (g_videoPlayer == nullptr || g_videoDecoderNode == nullptr) {
        LOGE("Video player or decoder node not initialized");
        return JNI_FALSE;
    }

    const char* videoPath = env->GetStringUTFChars(path, nullptr);
    if (videoPath == nullptr) {
        LOGE("Failed to get video path");
        return JNI_FALSE;
    }

    LOGD("Opening video file: %s", videoPath);
    bool result = g_videoPlayer->open(videoPath);
    
    if (result) {
        // 设置解码器节点的视频路径
        g_videoDecoderNode->setVideoPath(videoPath);
        
        // 设置渲染器节点的视频尺寸
        if (g_videoRendererNode) {
            int width = g_videoDecoderNode->getWidth();
            int height = g_videoDecoderNode->getHeight();
            g_videoRendererNode->setVideoSize(width, height);
        }
    }
    
    env->ReleaseStringUTFChars(path, videoPath);
    return result ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
playVideoNative(
        JNIEnv* env,
        jobject /* this */) {
    if (g_videoPlayer == nullptr || g_mediaPipeline == nullptr) {
        LOGE("Video player or media pipeline not initialized");
        return;
    }

    LOGD("Playing video");
    g_videoPlayer->play();
    g_mediaPipeline->start();
}

extern "C" JNIEXPORT void JNICALL
pauseVideoNative(
        JNIEnv* env,
        jobject /* this */) {
    if (g_videoPlayer == nullptr) {
        LOGE("Video player not initialized");
        return;
    }

    LOGD("Pausing video");
    g_videoPlayer->pause();
}

extern "C" JNIEXPORT void JNICALL
stopVideoNative(
        JNIEnv* env,
        jobject /* this */) {
    if (g_videoPlayer == nullptr || g_mediaPipeline == nullptr) {
        LOGE("Video player or media pipeline not initialized");
        return;
    }

    LOGD("Stopping video");
    g_videoPlayer->stop();
    g_mediaPipeline->stop();
}

extern "C" JNIEXPORT void JNICALL
seekToNative(
        JNIEnv* env,
        jobject /* this */,
        jint position) {
    if (g_videoPlayer == nullptr) {
        LOGE("Video player not initialized");
        return;
    }

    LOGD("Seeking to position: %d", position);
    g_videoPlayer->setPosition(position);
}

extern "C" JNIEXPORT jint JNICALL
getPositionNative(
        JNIEnv* env,
        jobject /* this */) {
    if (g_videoPlayer == nullptr) {
        LOGE("Video player not initialized");
        return 0;
    }

    int position = g_videoPlayer->getPosition();
    LOGD("Current position: %d", position);
    return position;
}

extern "C" JNIEXPORT jint JNICALL
getDurationNative(
        JNIEnv* env,
        jobject /* this */) {
    if (g_videoPlayer == nullptr) {
        LOGE("Video player not initialized");
        return 0;
    }

    int duration = g_videoPlayer->getDuration();
    LOGD("Video duration: %d", duration);
    return duration;
}

extern "C" JNIEXPORT void JNICALL
setSurfaceNative(
        JNIEnv* env,
        jobject /* this */,
        jobject surface) {
    // 释放之前的窗口
    if (g_nativeWindow != nullptr) {
        ANativeWindow_release(g_nativeWindow);
        g_nativeWindow = nullptr;
    }
// 创建媒体管道实例
    if (g_mediaPipeline == nullptr) {
        g_mediaPipeline = new MediaPipeline();
    }
    // 创建视频解码节点
    if (g_videoCaptureNode == nullptr) {
        g_videoCaptureNode = std::make_shared<VideoCaptureNode>();
        g_videoCaptureNode->init();
    }
    // 创建视频解码节点
    if (g_videoDecoderNode == nullptr) {
        g_videoDecoderNode = std::make_shared<VideoDecodeNode>();
        g_videoDecoderNode->init();
    }
    // 创建视频渲染节点
    if (g_videoRendererNode == nullptr) {
        g_videoRendererNode = std::make_shared<VideoRenderNode>();
        g_videoRendererNode->init();
    }
    
    // 创建YUV数据保存节点
    if (g_yuvDumpNode == nullptr) {
        g_yuvDumpNode = std::make_shared<YUVDumpNode>();
        g_yuvDumpNode->init();
    }

    if (g_encodedDumpNode == nullptr) {
        g_encodedDumpNode = std::make_shared<EncodedFrameDumpNode>();
        g_encodedDumpNode->init();
    }
    
    // 将节点添加到媒体管道
    g_mediaPipeline->addNode(g_videoCaptureNode);
    g_mediaPipeline->addNode(g_videoDecoderNode);
    g_mediaPipeline->addNode(g_videoRendererNode);
    g_mediaPipeline->addNode(g_yuvDumpNode);
    g_mediaPipeline->addNode(g_encodedDumpNode);

    // 连接节点
    g_videoCaptureNode->getOutputPort()->connect(g_videoDecoderNode->getInputPort());
//    g_videoCaptureNode->getOutputPort()->connect(g_encodedDumpNode->getInputPort());
    g_videoDecoderNode->getOutputPort()->connect(g_videoRendererNode->getInputPort());
//    g_videoDecoderNode->getOutputPort()->connect(g_yuvDumpNode->getInputPort());

    // 创建新的本地窗口
    if (surface != nullptr) {
        g_nativeWindow = ANativeWindow_fromSurface(env, surface);
        if (g_nativeWindow == nullptr) {
            LOGE("Failed to create native window");
        } else {
            LOGD("Native window created successfully");
            // 设置渲染器节点的窗口
            if (g_videoRendererNode) {
                g_videoRendererNode->setNativeWindow(g_nativeWindow);
            }
        }
    }
    g_mediaPipeline->start();

}

extern "C" JNIEXPORT void JNICALL
updateSurfaceSizeNative(
        JNIEnv* env,
        jobject /* this */,
        jint width,
        jint height) {
    if (g_nativeWindow == nullptr) {
        LOGE("Native window not initialized");
        return;
    }

    // 设置窗口尺寸
    int result = ANativeWindow_setBuffersGeometry(g_nativeWindow, width, height, WINDOW_FORMAT_RGBA_8888);
    if (result < 0) {
        LOGE("Failed to set buffer geometry: %d", result);
    } else {
        LOGD("Surface size updated to %dx%d", width, height);
    }
}

extern "C" JNIEXPORT void JNICALL
releaseSurfaceNative(
        JNIEnv* env,
        jobject /* this */) {
    if (g_nativeWindow != nullptr) {
        ANativeWindow_release(g_nativeWindow);
        g_nativeWindow = nullptr;
        LOGD("Native window released");
    }
}

extern "C" JNIEXPORT void JNICALL
releaseVideoPlayerNative(
        JNIEnv* env,
        jobject /* this */) {
    // 释放媒体管道（会自动停止所有节点）
    if (g_mediaPipeline != nullptr) {
        g_mediaPipeline->stop();
        delete g_mediaPipeline;
        g_mediaPipeline = nullptr;
        LOGD("Media pipeline released");
    }

    // 释放解码节点、渲染节点和YUV保存节点（通过智能指针自动管理）
    g_videoDecoderNode = nullptr;
    g_videoRendererNode = nullptr;
    g_yuvDumpNode = nullptr;
    LOGD("Video nodes released");

    // 释放视频播放器
    if (g_videoPlayer != nullptr) {
        delete g_videoPlayer;
        g_videoPlayer = nullptr;
        LOGD("Video player released");
    }

    // 释放窗口
    releaseSurfaceNative(env, nullptr);
}

extern "C" JNIEXPORT void JNICALL
enableYUVDump(
        JNIEnv* env,
        jobject /* this */) {
    if (g_yuvDumpNode == nullptr) {
        LOGE("YUV dump node not initialized");
        return;
    }

    LOGD("Enabling YUV data dump");
    g_yuvDumpNode->start();
}

extern "C" JNIEXPORT void JNICALL
disableYUVDump(
        JNIEnv* env,
        jobject /* this */) {
    if (g_yuvDumpNode == nullptr) {
        LOGE("YUV dump node not initialized");
        return;
    }

    LOGD("Disabling YUV data dump");
    g_yuvDumpNode->stop();
}

extern "C" JNIEXPORT void JNICALL
setYUVOutputPath(
        JNIEnv* env,
        jobject /* this */,
        jstring path) {
    if (g_yuvDumpNode == nullptr) {
        LOGE("YUV dump node not initialized");
        return;
    }

    const char* filePath = env->GetStringUTFChars(path, nullptr);
    if (filePath == nullptr) {
        LOGE("Failed to get output file path");
        return;
    }

    LOGD("Setting YUV output file path: %s", filePath);
    g_yuvDumpNode->setOutputFilePath(filePath);
    
    env->ReleaseStringUTFChars(path, filePath);
}

extern "C" JNIEXPORT void JNICALL
setSaveOneFrame(
        JNIEnv* env,
        jobject /* this */,
        jboolean saveOneFrame) {
    if (g_yuvDumpNode == nullptr) {
        LOGE("YUV dump node not initialized");
        return;
    }

    bool saveOne = (saveOneFrame == JNI_TRUE);
    LOGD("Setting save one frame: %d", saveOne);
    g_yuvDumpNode->setSaveOneFrame(saveOne);
}

extern "C" JNIEXPORT void JNICALL
setMaxDumpFrames(
        JNIEnv* env,
        jobject /* this */,
        jint maxFrames) {
    if (g_yuvDumpNode == nullptr) {
        LOGE("YUV dump node not initialized");
        return;
    }

    LOGD("Setting max dump frames: %d", maxFrames);
    g_yuvDumpNode->setMaxFrames(maxFrames);
}