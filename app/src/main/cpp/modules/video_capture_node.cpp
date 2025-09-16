#include "video_capture_node.h"
#include "pipeline/logger.h"
#include <thread>
#include <chrono>
#include <cstring>

#include "pipeline/common.h" // 引入EncodedFrame结构

VideoCaptureNode::VideoCaptureNode() : 
    NodeBase("VideoCaptureNode"),
    outputPort(this, false, "VideoCaptureOutput"),
    width(0), 
    height(0),
    running_(false),
    formatContext(nullptr),
    videoStreamIndex(-1),
    codecContext(nullptr) {
    LOGD("VideoCaptureNode constructor");
}

VideoCaptureNode::~VideoCaptureNode() {
    LOGD("VideoCaptureNode destructor");
    release();
}

bool VideoCaptureNode::init() {
    LOGD("Initializing video capture node");

    return true;
}

void VideoCaptureNode::start() {
    LOGD("Starting video capture");

    captureSource = "rtsp://192.168.3.76/live/test";
    if (captureSource.empty()) {
        LOGE("Capture source is empty");
        return;
    }
    
    // 初始化FFmpeg
    if (!initFFmpeg()) {
        LOGE("Failed to initialize FFmpeg");
        return;
    }
    
    running_ = true;
    worker_ = std::thread(&VideoCaptureNode::process, this);
    
    LOGD("Video capture started successfully");
}

bool VideoCaptureNode::initFFmpeg() {
    LOGD("Initializing FFmpeg for RTSP stream: %s", captureSource.c_str());
    
    // 打开RTSP流
    formatContext = avformat_alloc_context();
    if (!formatContext) {
        LOGE("Failed to allocate format context");
        return false;
    }
    
    // 打开输入流
    int ret = avformat_open_input(&formatContext, captureSource.c_str(), nullptr, nullptr);
    if (ret < 0) {
        LOGE("Failed to open RTSP stream: %s, error: %s", captureSource.c_str(), av_err2str(ret));
        return false;
    }

    // 获取流信息
    if (avformat_find_stream_info(formatContext, nullptr) < 0) {
        LOGE("Failed to find stream info");
        return false;
    }
    
    // 查找视频流
    for (unsigned int i = 0; i < formatContext->nb_streams; i++) {
        if (formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            videoStreamIndex = i;
            break;
        }
    }
    
    if (videoStreamIndex == -1) {
        LOGE("No video stream found");
        return false;
    }
    
    // 获取编解码器参数
    AVCodecParameters *codecParams = formatContext->streams[videoStreamIndex]->codecpar;
    
    // 查找解码器
    const AVCodec *codec = avcodec_find_decoder(codecParams->codec_id);
    if (!codec) {
        LOGE("Unsupported codec");
        return false;
    }
    
    // 分配解码器上下文
    codecContext = avcodec_alloc_context3(codec);
    if (!codecContext) {
        LOGE("Failed to allocate codec context");
        return false;
    }
    
    // 从编解码器参数填充解码器上下文
    if (avcodec_parameters_to_context(codecContext, codecParams) < 0) {
        LOGE("Failed to copy codec parameters to codec context");
        return false;
    }
    
    // 打开解码器
    if (avcodec_open2(codecContext, codec, nullptr) < 0) {
        LOGE("Failed to open codec");
        return false;
    }
    
    // 获取视频尺寸
    width = codecParams->width;
    height = codecParams->height;
    
    LOGD("FFmpeg initialized successfully: %dx%d, codec=%s", 
         width, height, codec->name);
    
    return true;
}

void VideoCaptureNode::process() {
    LOGD("Processing RTSP stream");
    
    AVPacket packet;
    av_init_packet(&packet);
    
    while (running_ && av_read_frame(formatContext, &packet) >= 0) {
        if (packet.stream_index == videoStreamIndex) {
            // 检测是否为I帧
            bool isIFrame = (packet.flags & AV_PKT_FLAG_KEY) != 0;
            
            // 创建EncodedFrame对象
            auto encodedFrame = std::make_shared<EncodedFrame>();
            
            // 从extradata中提取sps和pps并添加到I帧前面
            if (isIFrame && codecContext && codecContext->extradata && codecContext->extradata_size > 0) {
                LOGD("Found I frame, extracting SPS/PPS from extradata");
                
                uint8_t* newData = nullptr;
                int newSize = 0;
                
                // 根据编码类型处理extradata
                if (codecContext->codec_id == AV_CODEC_ID_H264) {
                    // H.264的extradata格式是AVCC格式
                    // 前4个字节是版本信息，之后是sps和pps的集合
                    newSize = codecContext->extradata_size + packet.size;
                    newData = new uint8_t[newSize];
                    
                    // 复制extradata到新缓冲区
                    memcpy(newData, codecContext->extradata, codecContext->extradata_size);
                    // 复制I帧数据到extradata后面
                    memcpy(newData + codecContext->extradata_size, packet.data, packet.size);
                    
                    LOGD("Added SPS/PPS to H.264 I-frame: extradata_size=%d, frame_size=%d, total_size=%d", 
                         codecContext->extradata_size, packet.size, newSize);
                } else if (codecContext->codec_id == AV_CODEC_ID_HEVC) {
                    // H.265的extradata格式
                    newSize = codecContext->extradata_size + packet.size;
                    newData = new uint8_t[newSize];
                    
                    // 复制extradata到新缓冲区
                    memcpy(newData, codecContext->extradata, codecContext->extradata_size);
                    // 复制I帧数据到extradata后面
                    memcpy(newData + codecContext->extradata_size, packet.data, packet.size);
                    
                    LOGD("Added SPS/PPS to H.265 I-frame: extradata_size=%d, frame_size=%d, total_size=%d", 
                         codecContext->extradata_size, packet.size, newSize);
                }
                
                // 如果成功创建了包含sps/pps的新数据
                if (newData) {
                    encodedFrame->data = newData;
                    encodedFrame->size = newSize;
                } else {
                    // 否则使用原始数据
                    encodedFrame->data = new uint8_t[packet.size];
                    memcpy(encodedFrame->data, packet.data, packet.size);
                    encodedFrame->size = packet.size;
                }
            } else {
                // 非I帧或没有extradata，直接使用原始数据
                encodedFrame->data = new uint8_t[packet.size];
                memcpy(encodedFrame->data, packet.data, packet.size);
                encodedFrame->size = packet.size;
            }
            
            encodedFrame->width = width;
            encodedFrame->height = height;
            encodedFrame->timestamp = packet.pts;
            
            // 根据codec_id设置format
            if (codecContext && codecContext->codec_id == AV_CODEC_ID_H264) {
                encodedFrame->format = 1; // H.264
            } else if (codecContext && codecContext->codec_id == AV_CODEC_ID_HEVC) {
                encodedFrame->format = 2; // H.265
            } else {
                encodedFrame->format = 0; // 未知格式
            }
            encodedFrame->codecType = (encodedFrame->format == 1) ? VIDEO_CODEC_H264 :
                                      (encodedFrame->format == 2) ? VIDEO_CODEC_H265 : VIDEO_CODEC_H264;
            
            // 发送到输出端口
            outputPort.deliver(encodedFrame);
        }
        
        // 释放packet资源
        av_packet_unref(&packet);
        
        // 短暂睡眠避免CPU占用过高
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    
    LOGD("Processing stopped");
}

void VideoCaptureNode::stop() {
    LOGD("Stopping video capture");
    
    running_ = false;
    if (worker_.joinable()) {
        worker_.join();
    }
    
    // 释放FFmpeg资源
    releaseFFmpeg();
    
    LOGD("Video capture stopped");
}

void VideoCaptureNode::releaseFFmpeg() {
    if (codecContext) {
        avcodec_close(codecContext);
        avcodec_free_context(&codecContext);
        codecContext = nullptr;
    }
    
    if (formatContext) {
        avformat_close_input(&formatContext);
        avformat_free_context(formatContext);
        formatContext = nullptr;
    }
    
    videoStreamIndex = -1;
}

void VideoCaptureNode::release() {
    LOGD("Releasing video capture resources");
    
    stop();
    
    // 释放FFmpeg网络资源
    avformat_network_deinit();
    
    width = 0;
    height = 0;
    captureSource.clear();
    
    LOGD("Video capture resources released");
}

void VideoCaptureNode::setCaptureSource(const std::string& source) {
    captureSource = source;
    LOGD("Setting capture source: %s", source.c_str());
}

Port<EncodedFrame>* VideoCaptureNode::getOutputPort() {
    return &outputPort;
}