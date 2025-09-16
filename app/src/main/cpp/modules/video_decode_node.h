#ifndef VIDEO_DECODER_NODE_H
#define VIDEO_DECODER_NODE_H

#include "common.h"
#include "pipeline/common.h"
#include "pipeline/logger.h"
#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <queue>

// 视频解码器节点
class VideoDecodeNode
        : public NodeBase,
          public Port<EncodedFrame>::DataSink,
          public std::enable_shared_from_this<VideoDecodeNode> {
public:
    VideoDecodeNode();

    ~VideoDecodeNode() override;

    // 初始化解码器
    bool init() override;

    // 开始解码
    void start() override;

    // 停止解码
    void stop() override;

    // 释放资源
    void release() override;

    // 设置视频文件路径
    void setVideoPath(const std::string &path);

    // 设置解码器配置
    void setDecoderConfig(int width, int height, const std::string& codecName, const uint8_t* csd0, size_t csd0Size, const uint8_t* csd1, size_t csd1Size);

    // 获取视频信息
    int getWidth() const { return width; }

    int getHeight() const { return height; }

    int getDuration() const { return duration; }

    Port<VideoFrame> *getOutputPort();

    Port<EncodedFrame> *getInputPort();

private:
    void onData(std::shared_ptr<EncodedFrame> data) override;
    
    // 初始化MediaCodec
    bool initMediaCodec();
    
    // 释放MediaCodec资源
    void releaseMediaCodec();
    
    void processFrame(std::shared_ptr<EncodedFrame> frame);

private:
    std::string videoPath; // 视频文件路径
    int width; // 视频宽度
    int height; // 视频高度
    int duration; // 视频时长（毫秒）
    std::string codecName; // 编解码器名称
    
    // MediaCodec相关
    void* mediaCodec; // MediaCodec对象指针
    int inputBufferCount; // 输入缓冲区数量
    int outputBufferCount; // 输出缓冲区数量
    
    // 解码器配置
    uint8_t* csd0; // 解码器特定数据0
    size_t csd0Size; // csd0大小
    uint8_t* csd1; // 解码器特定数据1
    size_t csd1Size; // csd1大小
    
    // 输入和输出端口
    Port<EncodedFrame> inputPort; // 输入端口
    Port<VideoFrame> outputPort; // 输出端口
    
    // 线程控制
    std::atomic<bool> running_; // 运行标志
    std::thread decodeThread_; // 解码线程
    
    // 互斥锁
    std::mutex mutex_; // 用于保护共享资源
    
    // 编码帧队列
    std::queue<std::shared_ptr<EncodedFrame>> frameQueue_; // 等待解码的编码帧队列
};

#endif // VIDEO_DECODER_NODE_H