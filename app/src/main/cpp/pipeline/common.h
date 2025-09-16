#ifndef MEDIA_COMMON_H
#define MEDIA_COMMON_H

#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <vector>
#include <map>
#include <string>
#include "utoolkit/task_queue/task_queue.h"

// 节点基类
class INode {
public:
    virtual ~INode() = default;
    virtual bool init() = 0;
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual void release() = 0;


};

class NodeBase : public INode {
public:
    NodeBase(const std::string& nodeName);
    virtual ~NodeBase() = default;
protected:
    std::shared_ptr<vi::TaskQueue> task_queue_;
};

// 端口类，用于节点间的连接
template<typename T>
class Port {
public:
    // DataSink直接使用外层Port的模板参数T
    class DataSink {
    public:
        virtual void onData(std::shared_ptr<T> data) = 0;
    };
    Port(INode* owner, bool isInput, const std::string& portName);

    void connect(Port<T>* other);
    void deliver(const std::shared_ptr<T>& frame);
    const std::string& getName() const { return name_; }
    void setName(const std::string& portName) { name_ = portName; }
    const bool isInput() const { return isInput_; }
    void setDataSink(DataSink* sink);

private:
    mutable std::mutex mutex_;
    INode* owner_;
    bool isInput_;
    std::vector<Port<T>*> connections_;
    std::string name_;
    DataSink* dataSink_;
};

class IPipeline {
public:
    // 添加节点到媒体管线
    virtual void addNode(std::shared_ptr<INode> node) = 0;

    // 启动所有节点
    virtual void start() = 0;

    // 停止所有节点
    virtual void stop() = 0;
};

// 视频帧数据结构
struct VideoFrame {
    uint8_t* data;
    int width;
    int height;
    int format; // 像素格式
    int64_t timestamp; // 时间戳
};

enum VideoCodeType {
    VIDEO_CODEC_H264 = 1,
    VIDEO_CODEC_H265 = 2,
    VIDEO_CODEC_VP8  = 3,
    VIDEO_CODEC_VP9  = 4,
    VIDEO_CODEC_AV1  = 5
};

struct EncodedFrame {
    uint8_t* data;
    uint32_t size;
    int width;
    int height;
    int format; // 像素格式
    int64_t timestamp; // 时间戳
    VideoCodeType codecType; // 编码类型
};



#endif // MEDIA_COMMON_H