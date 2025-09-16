#ifndef VIDEO_CAPTURE_NODE_H
#define VIDEO_CAPTURE_NODE_H

#include <string>
#include <memory>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include "pipeline/common.h" // 引入EncodedFrame
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
}
class VideoDecodeNode;

class VideoCaptureNode : public NodeBase {
public:
    VideoCaptureNode();
    ~VideoCaptureNode();
    
    bool init();
    void start();
    void process();
    void stop();
    void release();
    
    void setCaptureSource(const std::string& source);
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    
    // 获取输出端口
    Port<EncodedFrame>* getOutputPort();
    
private:
    // FFmpeg相关成员
    AVFormatContext* formatContext;
    AVCodecContext* codecContext;
    int videoStreamIndex;
    
    // 初始化FFmpeg
    bool initFFmpeg();
    
    // 释放FFmpeg资源
    void releaseFFmpeg();
    
    // 基础成员
    std::string captureSource;
    int width;
    int height;
    Port<EncodedFrame> outputPort;
    
    bool running_;
    std::thread worker_;
};

#endif // VIDEO_CAPTURE_NODE_H