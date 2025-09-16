#include "yuv_dump_node.h"
#include "pipeline/logger.h"
#include <chrono>
#include <thread>

YUVDumpNode::YUVDumpNode() : 
    NodeBase("YUVDumpNode"),
    inputPort(this, true, "YUVDumpNodeInput"),
    isRunning(false),
    saveOneFrame(false),
    savedFrames(0),
    maxFrames(-1),
    isFileOpen(false) {
    LOGD("YUVDumpNode constructor");
    
    // 设置默认输出文件路径
    std::stringstream ss;
    ss << "/data/data/com.example.videoplayer/" << "yuv_dump" << ".yuv";
    outputFilePath = ss.str();
}

YUVDumpNode::~YUVDumpNode() {
    LOGD("YUVDumpNode destructor");
    release();
}

bool YUVDumpNode::init() {
    LOGD("YUVDumpNode init");
    isRunning = false;
    savedFrames = 0;
    inputPort.setDataSink(this);
    return true;
}

void YUVDumpNode::start() {
    LOGD("YUVDumpNode start");
    
    if (!outputFile.is_open() && !outputFilePath.empty()) {
        std::lock_guard<std::mutex> lock(fileMutex);
        outputFile.open(outputFilePath, std::ios::binary);
        if (outputFile.is_open()) {
            LOGD("YUVDumpNode: YUV file opened: %s", outputFilePath.c_str());
            isFileOpen = true;
        } else {
            LOGE("YUVDumpNode: Failed to open YUV file: %s", outputFilePath.c_str());
            isFileOpen = false;
        }
    }
    
    isRunning = true;
}

void YUVDumpNode::stop() {
    LOGD("YUVDumpNode stop");
    isRunning = false;
    
    // 等待文件操作完成
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    std::lock_guard<std::mutex> lock(fileMutex);
    if (outputFile.is_open()) {
        outputFile.close();
        isFileOpen = false;
        LOGD("YUVDumpNode: YUV file closed: %s, saved %d frames", 
             outputFilePath.c_str(), savedFrames.load());
    }
}

void YUVDumpNode::release() {
    LOGD("YUVDumpNode release");
    stop();
    inputPort.setDataSink(nullptr);
}

void YUVDumpNode::setOutputFilePath(const std::string& filePath) {
    LOGD("YUVDumpNode setOutputFilePath: %s", filePath.c_str());
    
    // 如果当前文件是打开的，先关闭
    if (outputFile.is_open()) {
        std::lock_guard<std::mutex> lock(fileMutex);
        outputFile.close();
        isFileOpen = false;
        LOGD("YUVDumpNode: Closed previous YUV file: %s", outputFilePath.c_str());
    }
    
    outputFilePath = filePath;
    
    // 如果节点正在运行，立即打开新文件
    if (isRunning) {
        std::lock_guard<std::mutex> lock(fileMutex);
        outputFile.open(outputFilePath, std::ios::binary);
        if (outputFile.is_open()) {
            LOGD("YUVDumpNode: New YUV file opened: %s", outputFilePath.c_str());
            isFileOpen = true;
        } else {
            LOGE("YUVDumpNode: Failed to open new YUV file: %s", outputFilePath.c_str());
            isFileOpen = false;
        }
    }
}

Port<VideoFrame>* YUVDumpNode::getInputPort() {
    return &inputPort;
}

void YUVDumpNode::setSaveOneFrame(bool saveOneFrame) {
    this->saveOneFrame = saveOneFrame;
    if (saveOneFrame) {
        LOGD("YUVDumpNode set to save only one frame");
    } else {
        LOGD("YUVDumpNode set to save all frames");
    }
}

void YUVDumpNode::setMaxFrames(int maxFrames) {
    this->maxFrames = maxFrames;
    if (maxFrames > 0) {
        LOGD("YUVDumpNode set max frames to: %d", maxFrames);
    } else {
        LOGD("YUVDumpNode set to save unlimited frames");
    }
}

void YUVDumpNode::onData(std::shared_ptr<VideoFrame> data) {
    if (!data || !isRunning || !isFileOpen) {
        return;
    }
    
    // 检查是否达到帧数限制
    if (maxFrames > 0 && savedFrames >= maxFrames) {
        return;
    }
    
    // 提交任务到任务队列
    task_queue_->postTask([this, data]() {
        dumpFrameToFile(data);
        
        // 如果设置了只保存一帧且已经保存了一帧，停止节点
        if (saveOneFrame && savedFrames == 1) {
            LOGD("YUVDumpNode: One frame saved, stopping");
            this->stop();
        }
    });
}

void YUVDumpNode::dumpFrameToFile(std::shared_ptr<VideoFrame> frame) {
    if (!frame || !isFileOpen) {
        return;
    }
    
    // 计算YUV420P数据的大小
    int ySize = frame->width * frame->height;
    int uSize = (frame->width / 2) * (frame->height / 2);
    int vSize = uSize;
    int totalSize = ySize + uSize + vSize;
    
    LOGD("YUVDumpNode: Dumping frame to file: width=%d, height=%d, format=%d, timestamp=%lld, dataSize=%d", 
         frame->width, frame->height, frame->format, frame->timestamp, totalSize);
    
    // 验证数据指针不为空
    if (!frame->data) {
        LOGE("YUVDumpNode: Frame data pointer is null");
        return;
    }
    
    try {
        std::lock_guard<std::mutex> lock(fileMutex);
        if (outputFile.is_open()) {
            // 写入Y分量
            outputFile.write(reinterpret_cast<const char*>(frame->data), ySize);
            
            // 写入U分量
            uint8_t* uData = frame->data + ySize;
            outputFile.write(reinterpret_cast<const char*>(uData), uSize);
            
            // 写入V分量
            uint8_t* vData = uData + uSize;
            outputFile.write(reinterpret_cast<const char*>(vData), vSize);
            
            // 刷新文件缓冲区
            outputFile.flush();
            
            // 增加已保存帧数计数
            savedFrames++;
            
            LOGD("YUVDumpNode: Frame saved successfully, total frames: %d", savedFrames.load());
        }
    } catch (const std::exception& e) {
        LOGE("YUVDumpNode: Exception when writing frame to file: %s", e.what());
    }
}