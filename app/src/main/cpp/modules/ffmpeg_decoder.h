#ifndef FFMPEG_DECODER_H
#define FFMPEG_DECODER_H

#include "pipeline/common.h"
#include "pipeline/logger.h"
#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <queue>

// FFmpeg头文件
#include <libavcodec/avcodec.h>
#include <libavutil/frame.h>
#include <libavutil/pixdesc.h>

/**
 * FFmpeg解码器节点
 * 使用FFmpeg库进行视频解码，继承自NodeBase
 */
class FFmpegDecoder
        : public NodeBase,
          public Port<EncodedFrame>::DataSink,
          public std::enable_shared_from_this<FFmpegDecoder> {
public:
    FFmpegDecoder();
    ~FFmpegDecoder() override;

    // 初始化解码器
    bool init() override;

    // 开始解码
    void start() override;

    // 停止解码
    void stop() override;

    // 释放资源
    void release() override;

    // 设置解码器配置
    void setDecoderConfig(int width, int height, const std::string& codecName, 
                         const uint8_t* csd0 = nullptr, size_t csd0Size = 0, 
                         const uint8_t* csd1 = nullptr, size_t csd1Size = 0);

    // 获取视频信息
    int getWidth() const { return width_; }
    int getHeight() const { return height_; }

    // 获取输入输出端口
    Port<EncodedFrame>* getInputPort() { return &inputPort_; }
    Port<VideoFrame>* getOutputPort() { return &outputPort_; }

    // 设置日志级别
    void setLogLevel(int level);

private:
    // 实现DataSink接口
    void onData(std::shared_ptr<EncodedFrame> data) override;

    // 初始化FFmpeg解码器
    bool initFFmpegDecoder();

    // 释放FFmpeg资源
    void releaseFFmpegResources();

    // 解码线程函数
    void decodeThreadFunc();

    // 处理单个编码帧
    void processFrame(std::shared_ptr<EncodedFrame> frame);

    // 将AVFrame转换为VideoFrame
    std::shared_ptr<VideoFrame> convertAVFrameToVideoFrame(const AVFrame* avFrame);

private:
    int width_; // 视频宽度
    int height_; // 视频高度
    std::string codecName_; // 编解码器名称

    // FFmpeg相关资源
    AVCodec* codec_; // 编解码器
    AVCodecContext* codecContext_; // 编解码器上下文
    AVPacket* packet_; // 编码数据包
    AVFrame* frame_; // 解码后帧

    // 解码器配置
    uint8_t* csd0_; // 解码器特定数据0
    size_t csd0Size_; // csd0大小
    uint8_t* csd1_; // 解码器特定数据1
    size_t csd1Size_; // csd1大小

    // 输入和输出端口
    Port<EncodedFrame> inputPort_; // 输入端口
    Port<VideoFrame> outputPort_; // 输出端口

    // 线程控制
    std::atomic<bool> running_; // 运行标志
    std::thread decodeThread_; // 解码线程

    // 互斥锁和条件变量
    std::mutex mutex_; // 用于保护共享资源
    std::condition_variable condition_; // 用于线程同步

    // 编码帧队列
    std::queue<std::shared_ptr<EncodedFrame>> frameQueue_; // 等待解码的编码帧队列

    // 日志级别
    int logLevel_; // 0: 不输出日志, 1: 基本日志, 2: 详细日志
};

#endif // FFMPEG_DECODER_H