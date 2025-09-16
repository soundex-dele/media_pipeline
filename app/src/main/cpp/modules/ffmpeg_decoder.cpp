#include "ffmpeg_decoder.h"
#include <cstring>
#include <iostream>

// FFmpeg相关头文件
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/samplefmt.h>

FFmpegDecoder::FFmpegDecoder()
    : NodeBase("FFmpegDecoder"),
      width_(0),
      height_(0),
      codec_(nullptr),
      codecContext_(nullptr),
      packet_(nullptr),
      frame_(nullptr),
      csd0_(nullptr),
      csd0Size_(0),
      csd1_(nullptr),
      csd1Size_(0),
      inputPort_(this, true, "input"),
      outputPort_(this, false, "output"),
      running_(false),
      logLevel_(1) {
    // 初始化任务队列
    task_queue_ = std::make_shared<vi::TaskQueue>("FFmpegDecoderQueue");

    // 初始化FFmpeg资源
    packet_ = av_packet_alloc();
    frame_ = av_frame_alloc();

    if (!packet_ || !frame_) {
        LOG_ERROR("Failed to allocate FFmpeg packet or frame");
    }
}

FFmpegDecoder::~FFmpegDecoder() {
    release();
}

bool FFmpegDecoder::init() {
    if (logLevel_ >= 1) {
        LOG_INFO("Initializing FFmpegDecoder");
    }

    // 确保FFmpeg资源已分配
    if (!packet_ || !frame_) {
        LOG_ERROR("FFmpeg resources not allocated");
        return false;
    }

    // 初始化解码器
    if (!initFFmpegDecoder()) {
        LOG_ERROR("Failed to initialize FFmpeg decoder");
        return false;
    }

    if (logLevel_ >= 1) {
        LOG_INFO("FFmpegDecoder initialized successfully");
    }
    return true;
}

void FFmpegDecoder::start() {
    if (logLevel_ >= 1) {
        LOG_INFO("Starting FFmpegDecoder");
    }

    // 启动解码线程
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) {
            running_ = true;
            decodeThread_ = std::thread(&FFmpegDecoder::decodeThreadFunc, this);
        }
    }

    if (logLevel_ >= 1) {
        LOG_INFO("FFmpegDecoder started");
    }
}

void FFmpegDecoder::stop() {
    if (logLevel_ >= 1) {
        LOG_INFO("Stopping FFmpegDecoder");
    }

    // 停止解码线程
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
        condition_.notify_one(); // 唤醒等待的线程
    }

    // 等待线程结束
    if (decodeThread_.joinable()) {
        decodeThread_.join();
    }

    // 清空帧队列
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<std::shared_ptr<EncodedFrame>> empty;
        std::swap(frameQueue_, empty);
    }

    if (logLevel_ >= 1) {
        LOG_INFO("FFmpegDecoder stopped");
    }
}

void FFmpegDecoder::release() {
    if (logLevel_ >= 1) {
        LOG_INFO("Releasing FFmpegDecoder resources");
    }

    // 停止解码器
    stop();

    // 释放FFmpeg资源
    releaseFFmpegResources();

    // 释放CSD数据
    if (csd0_) {
        delete[] csd0_;
        csd0_ = nullptr;
        csd0Size_ = 0;
    }
    if (csd1_) {
        delete[] csd1_;
        csd1_ = nullptr;
        csd1Size_ = 0;
    }

    // 释放packet和frame
    if (packet_) {
        av_packet_free(&packet_);
        packet_ = nullptr;
    }
    if (frame_) {
        av_frame_free(&frame_);
        frame_ = nullptr;
    }

    if (logLevel_ >= 1) {
        LOG_INFO("FFmpegDecoder resources released");
    }
}

void FFmpegDecoder::setDecoderConfig(int width, int height, const std::string& codecName,
                                    const uint8_t* csd0, size_t csd0Size,
                                    const uint8_t* csd1, size_t csd1Size) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    width_ = width;
    height_ = height;
    codecName_ = codecName;
    
    // 释放旧的CSD数据
    if (csd0_) {
        delete[] csd0_;
        csd0_ = nullptr;
        csd0Size_ = 0;
    }
    if (csd1_) {
        delete[] csd1_;
        csd1_ = nullptr;
        csd1Size_ = 0;
    }
    
    // 复制新的CSD数据
    if (csd0 && csd0Size > 0) {
        csd0_ = new uint8_t[csd0Size];
        std::memcpy(csd0_, csd0, csd0Size);
        csd0Size_ = csd0Size;
    }
    if (csd1 && csd1Size > 0) {
        csd1_ = new uint8_t[csd1Size];
        std::memcpy(csd1_, csd1, csd1Size);
        csd1Size_ = csd1Size;
    }
    
    if (logLevel_ >= 1) {
        LOG_INFO("Decoder config set: width=%d, height=%d, codec=%s", width, height, codecName.c_str());
    }
    
    // 如果解码器已初始化，重新初始化
    if (codecContext_) {
        releaseFFmpegResources();
        initFFmpegDecoder();
    }
}

void FFmpegDecoder::setLogLevel(int level) {
    logLevel_ = level;
}

void FFmpegDecoder::onData(std::shared_ptr<EncodedFrame> data) {
    if (!running_) {
        if (logLevel_ >= 2) {
            LOG_WARNING("Decoder not running, dropping frame");
        }
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        frameQueue_.push(data);
    }
    
    // 通知解码线程有新数据
    condition_.notify_one();
}

bool FFmpegDecoder::initFFmpegDecoder() {
    if (codecName_.empty()) {
        LOG_ERROR("Codec name is empty");
        return false;
    }
    
    // 查找解码器
    AVCodecID codecId;
    if (codecName_ == "h264") {
        codecId = AV_CODEC_ID_H264;
    } else if (codecName_ == "hevc" || codecName_ == "h265") {
        codecId = AV_CODEC_ID_HEVC;
    } else if (codecName_ == "vp8") {
        codecId = AV_CODEC_ID_VP8;
    } else if (codecName_ == "vp9") {
        codecId = AV_CODEC_ID_VP9;
    } else if (codecName_ == "av1") {
        codecId = AV_CODEC_ID_AV1;
    } else {
        // 尝试通过名称查找
        codec_ = avcodec_find_decoder_by_name(codecName_.c_str());
        if (!codec_) {
            LOG_ERROR("Codec %s not found", codecName_.c_str());
            return false;
        }
    }
    
    // 如果没有通过名称找到，使用ID查找
    if (!codec_) {
        codec_ = avcodec_find_decoder(codecId);
        if (!codec_) {
            LOG_ERROR("Codec ID %d not found", codecId);
            return false;
        }
    }
    
    // 创建解码器上下文
    codecContext_ = avcodec_alloc_context3(codec_);
    if (!codecContext_) {
        LOG_ERROR("Failed to allocate codec context");
        return false;
    }
    
    // 设置解码器参数
    if (width_ > 0) codecContext_->width = width_;
    if (height_ > 0) codecContext_->height = height_;
    
    // 设置CSD数据（对于H.264和H.265等编解码器）
    if (csd0_ && csd0Size_ > 0) {
        av_buffer_unref(&codecContext_->extradata_buf);
        codecContext_->extradata = (uint8_t*)av_mallocz(csd0Size_ + AV_INPUT_BUFFER_PADDING_SIZE);
        if (!codecContext_->extradata) {
            LOG_ERROR("Failed to allocate extradata");
            return false;
        }
        std::memcpy(codecContext_->extradata, csd0_, csd0Size_);
        codecContext_->extradata_size = csd0Size_;
    }
    
    // 打开解码器
    if (avcodec_open2(codecContext_, codec_, nullptr) < 0) {
        LOG_ERROR("Failed to open codec");
        return false;
    }
    
    if (logLevel_ >= 1) {
        LOG_INFO("FFmpeg decoder initialized: %s", codec_->long_name);
    }
    
    return true;
}

void FFmpegDecoder::releaseFFmpegResources() {
    if (codecContext_) {
        avcodec_free_context(&codecContext_);
        codecContext_ = nullptr;
    }
    codec_ = nullptr;
}

void FFmpegDecoder::decodeThreadFunc() {
    if (logLevel_ >= 2) {
        LOG_INFO("Decode thread started");
    }
    
    while (running_) {
        std::shared_ptr<EncodedFrame> frame;
        
        // 等待新的帧数据
        {
            std::unique_lock<std::mutex> lock(mutex_);
            condition_.wait(lock, [this] { 
                return !running_ || !frameQueue_.empty(); 
            });
            
            // 如果停止运行，退出循环
            if (!running_ && frameQueue_.empty()) {
                break;
            }
            
            // 获取队列中的第一个帧
            if (!frameQueue_.empty()) {
                frame = frameQueue_.front();
                frameQueue_.pop();
            }
        }
        
        // 处理帧数据
        if (frame) {
            processFrame(frame);
        }
    }
    
    if (logLevel_ >= 2) {
        LOG_INFO("Decode thread stopped");
    }
}

void FFmpegDecoder::processFrame(std::shared_ptr<EncodedFrame> frame) {
    if (!codecContext_ || !packet_ || !frame_) {
        LOG_ERROR("Decoder not initialized properly");
        return;
    }
    
    // 设置packet数据
    av_packet_unref(packet_);
    packet_->data = frame->data;
    packet_->size = frame->size;
    packet_->pts = frame->timestamp;
    packet_->dts = frame->timestamp;
    
    // 发送数据包到解码器
    int ret = avcodec_send_packet(codecContext_, packet_);
    if (ret < 0) {
        if (logLevel_ >= 1) {
            LOG_ERROR("Error sending packet to decoder: %d", ret);
        }
        return;
    }
    
    // 接收解码后的帧
    while (ret >= 0) {
        ret = avcodec_receive_frame(codecContext_, frame_);
        
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            // 需要更多数据或解码结束
            break;
        } else if (ret < 0) {
            if (logLevel_ >= 1) {
                LOG_ERROR("Error receiving frame from decoder: %d", ret);
            }
            break;
        }
        
        // 转换并传递解码后的帧
        std::shared_ptr<VideoFrame> videoFrame = convertAVFrameToVideoFrame(frame_);
        if (videoFrame) {
            // 通过输出端口传递帧
            outputPort_.deliver(videoFrame);
        }
    }
}

std::shared_ptr<VideoFrame> FFmpegDecoder::convertAVFrameToVideoFrame(const AVFrame* avFrame) {
    if (!avFrame) {
        return nullptr;
    }
    
    // 创建VideoFrame
    auto videoFrame = std::make_shared<VideoFrame>();
    videoFrame->width = avFrame->width;
    videoFrame->height = avFrame->height;
    videoFrame->timestamp = avFrame->pts;
    
    // 根据像素格式设置format
    switch (avFrame->format) {
        case AV_PIX_FMT_YUV420P:
            videoFrame->format = 0; // YUV420P
            break;
        case AV_PIX_FMT_NV12:
            videoFrame->format = 1; // NV12
            break;
        case AV_PIX_FMT_RGBA:
            videoFrame->format = 2; // RGBA
            break;
        default:
            if (logLevel_ >= 1) {
                LOG_WARNING("Unsupported pixel format: %d", avFrame->format);
            }
            return nullptr;
    }
    
    // 计算帧数据大小
    int frameSize = av_image_get_buffer_size(
        static_cast<AVPixelFormat>(avFrame->format),
        avFrame->width, avFrame->height, 1);
    
    // 分配内存并复制数据
    videoFrame->data = new uint8_t[frameSize];
    if (!videoFrame->data) {
        LOG_ERROR("Failed to allocate memory for video frame");
        return nullptr;
    }
    
    // 复制数据到连续内存
    av_image_copy_to_buffer(
        videoFrame->data, frameSize,
        const_cast<uint8_t* const*>(avFrame->data),
        const_cast<int*>(avFrame->linesize),
        static_cast<AVPixelFormat>(avFrame->format),
        avFrame->width, avFrame->height, 1);
    
    if (logLevel_ >= 2) {
        LOG_INFO("Converted frame: %dx%d, format=%d, size=%d bytes",
                 avFrame->width, avFrame->height, avFrame->format, frameSize);
    }
    
    return videoFrame;
}