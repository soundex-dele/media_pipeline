#include "video_capture_node.h"
#include "pipeline/logger.h"

VideoCaptureNode::VideoCaptureNode() : width(0), height(0) {
    LOGD("构造函数被调用");
}

VideoCaptureNode::~VideoCaptureNode() {
    LOGD("析构函数被调用");
}

bool VideoCaptureNode::init() {
    LOGD("初始化成功");
    return true;
}

void VideoCaptureNode::start() {
    if (!init()) {
        LOGE("初始化失败");
        return;
    }
    running_ = true;
    LOGD("开始采集");
}

void VideoCaptureNode::process() {
    LOGD("处理采集数据");
}

void VideoCaptureNode::stop() {
    running_ = false;
    LOGD("停止采集");
}

void VideoCaptureNode::release() {
    LOGD("释放资源");
}

void VideoCaptureNode::setCaptureSource(const std::string& source) {
    captureSource = source;
    LOGD("设置采集源: %s", source.c_str());
}