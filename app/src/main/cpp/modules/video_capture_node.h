#ifndef VIDEO_CAPTURE_NODE_H
#define VIDEO_CAPTURE_NODE_H

#include "common.h"
#include <string>
#include <memory>
#include "video_decode_node.h" // 引入VideoFrame结构

// 视频采集节点
class VideoCaptureNode : public NodeBase {
public:
    VideoCaptureNode();
    ~VideoCaptureNode() override;
    
    // 初始化采集器
    bool init() override;
    
    // 开始采集
    void start() override;
    
    // 停止采集
    void stop() override;
    
    // 释放资源
    void release() override;
    
    // 设置采集源
    void setCaptureSource(const std::string& source);
    
    // 获取采集信息
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    
private:
    std::string captureSource; // 采集源（如摄像头ID、文件路径等）
    int width; // 采集宽度
    int height; // 采集高度
    
    // 输出端口
    std::shared_ptr<Port<VideoFrame>> outputPort;
    std::thread worker_;
    bool running_;
};

#endif // VIDEO_CAPTURE_NODE_H