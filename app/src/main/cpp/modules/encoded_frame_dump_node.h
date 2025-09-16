#ifndef ENCODED_FRAME_DUMP_NODE_H
#define ENCODED_FRAME_DUMP_NODE_H

#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <fstream>
#include "pipeline/common.h"

// 编码帧数据保存节点
class EncodedFrameDumpNode : public NodeBase, 
                             public Port<EncodedFrame>::DataSink, 
                             public std::enable_shared_from_this<EncodedFrameDumpNode> {
public:
    EncodedFrameDumpNode();
    ~EncodedFrameDumpNode() override;
    
    // 初始化节点
    bool init() override;
    
    // 开始保存数据
    void start() override;
    
    // 停止保存数据
    void stop() override;
    
    // 释放资源
    void release() override;
    
    // 设置输出文件路径
    void setOutputFilePath(const std::string& filePath);
    
    // 获取输入端口
    Port<EncodedFrame>* getInputPort();
    
    // 设置是否只保存一帧
    void setSaveOneFrame(bool saveOneFrame);
    
    // 设置保存的帧数限制
    void setMaxFrames(int maxFrames);

private:
    // 处理接收到的编码帧数据
    void onData(std::shared_ptr<EncodedFrame> data) override;
    
    // 将编码帧数据写入文件
    void dumpFrameToFile(std::shared_ptr<EncodedFrame> frame);
    
    // 输入端口
    Port<EncodedFrame> inputPort;
    
    // 输出文件路径
    std::string outputFilePath;
    
    // 文件流
    std::ofstream outputFile;
    
    // 互斥锁，保护文件操作
    std::mutex fileMutex;
    
    // 运行状态标志
    std::atomic<bool> isRunning;
    
    // 只保存一帧标志
    std::atomic<bool> saveOneFrame;
    
    // 已保存的帧数
    std::atomic<int> savedFrames;
    
    // 最大保存帧数限制
    std::atomic<int> maxFrames;
    
    // 文件是否已经打开
    bool isFileOpen;
};

#endif // ENCODED_FRAME_DUMP_NODE_H