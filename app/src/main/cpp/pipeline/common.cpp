#include "common.h"
#include "utoolkit/task_queue/task_queue.h"

#include "pipeline/logger.h"


template<typename T>
Port<T>::Port(INode *owner, bool isInput, const std::string &portName)
        : owner_(owner), isInput_(isInput), name_(portName) {

}

// Port模板类成员函数实现
template<typename T>
void Port<T>::connect(Port<T> *other) {
    if (isInput_ != other->isInput()) {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.push_back(other);
        LOGI("Connected ports: %s -> %s", name_.c_str(), other->getName().c_str());
    }
}

template<typename T>
void Port<T>::deliver(const std::shared_ptr<T> &frame) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!connections_.empty()) {
        for (auto *port: connections_) {
            LOGI("Pushing frame to connected port: %s, current port: %s", port->getName().c_str(),
                 name_.c_str());
            port->deliver(frame);
        }
    } else {
        LOGI("Pushing frame to queue, current port: %s", name_.c_str());
        if (dataSink_) {
            dataSink_->onData(frame);
        }
    }
}

template<typename T>
void Port<T>::setDataSink(std::shared_ptr<DataSink> sink) {
    dataSink_ = sink;
}

NodeBase::NodeBase(const std::string &nodeName) : task_queue_(vi::TaskQueue::create(nodeName)) {

}

// 显式实例化Port模板以避免链接错误
template class Port<VideoFrame>;
template class Port<EncodedFrame>;
