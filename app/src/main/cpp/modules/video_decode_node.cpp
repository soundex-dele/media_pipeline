#include "video_decode_node.h"
#include <thread>
#include <chrono>
#include <cstring>
#include "pipeline/logger.h"
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#include <queue>

VideoDecodeNode::VideoDecodeNode() :
        NodeBase("VideoDecodeNode"),
        inputPort(this, true, "VideoDecoderNodeInput"),
        outputPort(this, false, "VideoDecoderNodeOutput"),
        width(0),
        height(0),
        duration(0),
        mediaCodec(nullptr),
        inputBufferCount(0),
        outputBufferCount(0),
        csd0(nullptr),
        csd0Size(0),
        csd1(nullptr),
        csd1Size(0),
        running_(false) {
    LOGD("VideoDecodeNode constructor");
}

VideoDecodeNode::~VideoDecodeNode() {
    LOGD("VideoDecodeNode destructor");
    release();
}

bool VideoDecodeNode::init() {
    LOGD("Initializing video decoder");

    // 设置输入端口的数据接收器
    inputPort.setDataSink(this);

    // 初始化默认参数
    width = 1280;
    height = 720;
    duration = 0;

    return true;
}

void VideoDecodeNode::start() {
    LOGD("Starting video decoder");

}

void VideoDecodeNode::stop() {
    LOGD("Stopping video decoder");

    // 停止解码线程
    running_ = false;
    if (decodeThread_.joinable()) {
        decodeThread_.join();
    }

    // 停止MediaCodec
    if (mediaCodec) {
        AMediaCodec_stop(static_cast<AMediaCodec *>(mediaCodec));
    }
}

void VideoDecodeNode::release() {
    LOGD("Releasing video decoder resources");

    // 停止解码
    stop();

    // 释放MediaCodec资源
    releaseMediaCodec();

    // 释放CSD数据
    if (csd0) {
        delete[] csd0;
        csd0 = nullptr;
        csd0Size = 0;
    }
    if (csd1) {
        delete[] csd1;
        csd1 = nullptr;
        csd1Size = 0;
    }

    // 清空队列
    std::queue<std::shared_ptr<EncodedFrame>> empty;
    std::swap(frameQueue_, empty);

    // 重置视频信息
    width = 0;
    height = 0;
    duration = 0;
    videoPath.clear();
    inputPort.setDataSink(nullptr);
}

void VideoDecodeNode::setVideoPath(const std::string &path) {
    LOGD("Setting video path: %s", path.c_str());
    videoPath = path;
}

void VideoDecodeNode::setDecoderConfig(int width, int height, const std::string &codecName,
                                       const uint8_t *csd0, size_t csd0Size, const uint8_t *csd1,
                                       size_t csd1Size) {
    LOGD("Setting decoder config: width=%d, height=%d, codec=%s", width, height, codecName.c_str());

    // 设置视频尺寸
    this->width = width;
    this->height = height;

    // 设置编解码器名称
    this->codecName = codecName;

    // 复制CSD数据
    if (csd0 && csd0Size > 0) {
        if (this->csd0) {
            delete[] this->csd0;
        }
        this->csd0 = new uint8_t[csd0Size];
        memcpy(this->csd0, csd0, csd0Size);
        this->csd0Size = csd0Size;
    }

    if (csd1 && csd1Size > 0) {
        if (this->csd1) {
            delete[] this->csd1;
        }
        this->csd1 = new uint8_t[csd1Size];
        memcpy(this->csd1, csd1, csd1Size);
        this->csd1Size = csd1Size;
    }
}

Port<VideoFrame> *VideoDecodeNode::getOutputPort() {
    return &outputPort;
}

Port<EncodedFrame> *VideoDecodeNode::getInputPort() {
    return &inputPort;
}

void VideoDecodeNode::onData(std::shared_ptr<EncodedFrame> frame) {
    LOGD("Received encoded frame: size=%zu, timestamp=%lld", frame->size, frame->timestamp);

    if (!frame || !frame->data) {
        LOGE("Invalid encoded frame received");
        return;
    }
    task_queue_->postTask([this, frame]() {
        if (!mediaCodec) {
            // 初始化MediaCodec
            if (frame->codecType == VideoCodeType::VIDEO_CODEC_H264) {
                codecName = "video/avc";
            } else if (frame->codecType == VideoCodeType::VIDEO_CODEC_H265) {
                codecName = "video/hevc";
            } else {
                LOGE("Unsupported codec type: %d", frame->codecType);
                return;
            }
            if (!initMediaCodec()) {
                LOGE("Failed to initialize MediaCodec");
                return;
            }
        }
        processFrame(frame);
    });

}

bool VideoDecodeNode::initMediaCodec() {
    LOGD("Initializing MediaCodec");

    std::lock_guard<std::mutex> lock(mutex_);

    // 如果已经初始化了MediaCodec，先释放
    if (mediaCodec) {
        releaseMediaCodec();
    }

    try {
        // 检查编解码器名称是否有效
        if (codecName.empty()) {
            LOGE("Codec name is empty");
            return false;
        }

        // 创建MediaCodec
        AMediaCodec *codec = AMediaCodec_createDecoderByType(codecName.c_str());
        if (!codec) {
            LOGE("Failed to create MediaCodec for type: %s", codecName.c_str());
            return false;
        }

        // 创建MediaFormat
        AMediaFormat *format = AMediaFormat_new();
        if (!format) {
            LOGE("Failed to create MediaFormat");
            AMediaCodec_delete(codec);
            return false;
        }

        // 设置格式参数
        AMediaFormat_setString(format, AMEDIAFORMAT_KEY_MIME, codecName.c_str());
        AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_WIDTH, width);
        AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_HEIGHT, height);
        AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_COLOR_FORMAT, 19);

        // 设置CSD数据
        if (csd0 && csd0Size > 0) {
            AMediaFormat_setBuffer(format, "csd-0", csd0, csd0Size);
        }

        if (csd1 && csd1Size > 0) {
            AMediaFormat_setBuffer(format, "csd-1", csd1, csd1Size);
        }

        // 配置MediaCodec
        media_status_t status = AMediaCodec_configure(codec, format, nullptr, nullptr, 0);
        AMediaFormat_delete(format);

        if (status != AMEDIA_OK) {
            LOGE("Failed to configure MediaCodec, status: %d", status);
            AMediaCodec_delete(codec);
            return false;
        }

        // 启动MediaCodec
        status = AMediaCodec_start(codec);
        if (status != AMEDIA_OK) {
            LOGE("Failed to start MediaCodec, status: %d", status);
            AMediaCodec_delete(codec);
            return false;
        }

        // 保存MediaCodec指针
        mediaCodec = codec;

        LOGD("MediaCodec initialized successfully");
        return true;

    } catch (const std::exception &e) {
        LOGE("Exception during MediaCodec initialization: %s", e.what());
        return false;
    }
}

void VideoDecodeNode::releaseMediaCodec() {
    LOGD("Releasing MediaCodec");

    if (mediaCodec) {
        try {
            AMediaCodec_stop(static_cast<AMediaCodec *>(mediaCodec));
            AMediaCodec_delete(static_cast<AMediaCodec *>(mediaCodec));
        } catch (const std::exception &e) {
            LOGE("Exception during MediaCodec release: %s", e.what());
        }
    }

    mediaCodec = nullptr;
    inputBufferCount = 0;
    outputBufferCount = 0;
}

void VideoDecodeNode::processFrame(std::shared_ptr<EncodedFrame> frame) {
    AMediaCodec *codec = static_cast<AMediaCodec *>(mediaCodec);
    if (!codec) {
        LOGE("MediaCodec is not initialized");
        return;
    }

    AMediaCodecBufferInfo info;
    int64_t timeoutUs = 10000; // 10ms timeout

    std::shared_ptr<EncodedFrame> currentFrame = frame;

    if (!currentFrame) {
        return;
    }
    // 尝试获取输入缓冲区
    ssize_t inputBufferId = AMediaCodec_dequeueInputBuffer(codec, timeoutUs);
    if (inputBufferId >= 0) {
        // 获取输入缓冲区
        size_t bufferSize;
        uint8_t *buffer = AMediaCodec_getInputBuffer(codec, inputBufferId, &bufferSize);

        if (buffer && currentFrame->size <= bufferSize) {
            // 复制数据到输入缓冲区
            memcpy(buffer, currentFrame->data, currentFrame->size);

            // 提交输入缓冲区
            media_status_t status = AMediaCodec_queueInputBuffer(codec, inputBufferId,
                                                                 0, currentFrame->size,
                                                                 currentFrame->timestamp, 0);

            if (status != AMEDIA_OK) {
                LOGE("Failed to queue input buffer, status: %d", status);
            }
        } else {
            LOGE("Failed to get input buffer or data too large");
        }
    } else if (inputBufferId == AMEDIACODEC_INFO_TRY_AGAIN_LATER) {
        // 没有可用的输入缓冲区，稍后再试
        LOGD("No input buffer available, try again later");
    }

    // 尝试获取输出缓冲区
    ssize_t outputBufferId = AMediaCodec_dequeueOutputBuffer(codec, &info, timeoutUs);

    if (outputBufferId >= 0) {
        // 获取输出缓冲区的数据
        size_t outputSize;
        uint8_t *outputBuffer = AMediaCodec_getOutputBuffer(codec, outputBufferId, &outputSize);
        AMediaFormat* format = AMediaCodec_getOutputFormat(codec);
        int colorFormat = 0;
        AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_COLOR_FORMAT, &colorFormat);

        if (outputBuffer && (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) == 0) {
            // 创建VideoFrame对象
            auto videoFrame = std::make_shared<VideoFrame>();
            videoFrame->data = new uint8_t[info.size];
            memcpy(videoFrame->data, outputBuffer + info.offset, info.size);
            videoFrame->width = width;
            videoFrame->height = height;
            videoFrame->format = 0; // YUV420p
            videoFrame->timestamp = info.presentationTimeUs;

            // 输出解码后的帧
            outputPort.deliver(videoFrame);
        }

        // 释放输出缓冲区
        AMediaCodec_releaseOutputBuffer(codec, outputBufferId, false);
    } else if (outputBufferId == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
        // 输出格式发生变化
        AMediaFormat *newFormat = AMediaCodec_getOutputFormat(codec);
        if (newFormat) {
            int32_t newWidth = 0, newHeight = 0;
            if (AMediaFormat_getInt32(newFormat, AMEDIAFORMAT_KEY_WIDTH, &newWidth) &&
                AMediaFormat_getInt32(newFormat, AMEDIAFORMAT_KEY_HEIGHT, &newHeight)) {
                std::lock_guard<std::mutex> lock(mutex_);
                width = newWidth;
                height = newHeight;
                LOGD("Output format changed: %dx%d", width, height);
            }
            AMediaFormat_delete(newFormat);
        }
    } else if (outputBufferId == AMEDIACODEC_INFO_TRY_AGAIN_LATER) {
        // 没有可用的输出缓冲区，短暂睡眠避免CPU占用过高
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

}
