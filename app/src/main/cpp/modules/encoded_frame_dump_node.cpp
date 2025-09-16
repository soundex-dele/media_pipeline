#include "encoded_frame_dump_node.h"
#include "pipeline/logger.h"
#include <chrono>
#include <thread>
#include <sstream>

EncodedFrameDumpNode::EncodedFrameDumpNode() : 
    NodeBase("EncodedFrameDumpNode"),
    inputPort(this, true, "EncodedFrameDumpNodeInput"),
    isRunning(false),
    saveOneFrame(false),
    savedFrames(0),
    maxFrames(-1),
    isFileOpen(false) {
    LOGD("EncodedFrameDumpNode constructor");
    
    // 设置默认输出文件路径
    std::stringstream ss;
    ss << "/data/data/com.example.videoplayer/" << "encoded_dump" << ".bin";
    outputFilePath = ss.str();
}

EncodedFrameDumpNode::~EncodedFrameDumpNode() {
    LOGD("EncodedFrameDumpNode destructor");
    release();
}

bool EncodedFrameDumpNode::init() {
    LOGD("EncodedFrameDumpNode init");
    isRunning = false;
    savedFrames = 0;
    inputPort.setDataSink(this);
    return true;
}

void EncodedFrameDumpNode::start() {
    LOGD("EncodedFrameDumpNode start");
    
    if (!outputFile.is_open() && !outputFilePath.empty()) {
        std::lock_guard<std::mutex> lock(fileMutex);
        outputFile.open(outputFilePath, std::ios::binary);
        if (outputFile.is_open()) {
            LOGD("EncodedFrameDumpNode: Encoded file opened: %s", outputFilePath.c_str());
            isFileOpen = true;
        } else {
            LOGE("EncodedFrameDumpNode: Failed to open encoded file: %s", outputFilePath.c_str());
            isFileOpen = false;
        }
    }
    
    isRunning = true;
}

void EncodedFrameDumpNode::stop() {
    LOGD("EncodedFrameDumpNode stop");
    isRunning = false;
    
    // 等待文件操作完成
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    std::lock_guard<std::mutex> lock(fileMutex);
    if (outputFile.is_open()) {
        outputFile.close();
        isFileOpen = false;
        LOGD("EncodedFrameDumpNode: Encoded file closed: %s, saved %d frames", 
             outputFilePath.c_str(), savedFrames.load());
    }
}

void EncodedFrameDumpNode::release() {
    LOGD("EncodedFrameDumpNode release");
    stop();
    inputPort.setDataSink(nullptr);
}

void EncodedFrameDumpNode::setOutputFilePath(const std::string& filePath) {
    LOGD("EncodedFrameDumpNode setOutputFilePath: %s", filePath.c_str());
    
    // 如果当前文件是打开的，先关闭
    if (outputFile.is_open()) {
        std::lock_guard<std::mutex> lock(fileMutex);
        outputFile.close();
        isFileOpen = false;
        LOGD("EncodedFrameDumpNode: Closed previous encoded file: %s", outputFilePath.c_str());
    }
    
    outputFilePath = filePath;
    
    // 如果节点正在运行，立即打开新文件
    if (isRunning) {
        std::lock_guard<std::mutex> lock(fileMutex);
        outputFile.open(outputFilePath, std::ios::binary);
        if (outputFile.is_open()) {
            LOGD("EncodedFrameDumpNode: New encoded file opened: %s", outputFilePath.c_str());
            isFileOpen = true;
        } else {
            LOGE("EncodedFrameDumpNode: Failed to open new encoded file: %s", outputFilePath.c_str());
            isFileOpen = false;
        }
    }
}

Port<EncodedFrame>* EncodedFrameDumpNode::getInputPort() {
    return &inputPort;
}

void EncodedFrameDumpNode::setSaveOneFrame(bool saveOneFrame) {
    this->saveOneFrame = saveOneFrame;
    if (saveOneFrame) {
        LOGD("EncodedFrameDumpNode set to save only one frame");
    } else {
        LOGD("EncodedFrameDumpNode set to save all frames");
    }
}

void EncodedFrameDumpNode::setMaxFrames(int maxFrames) {
    this->maxFrames = maxFrames;
    if (maxFrames > 0) {
        LOGD("EncodedFrameDumpNode set max frames to: %d", maxFrames);
    } else {
        LOGD("EncodedFrameDumpNode set to save unlimited frames");
    }
}

void EncodedFrameDumpNode::onData(std::shared_ptr<EncodedFrame> data) {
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
            LOGD("EncodedFrameDumpNode: One frame saved, stopping");
            this->stop();
        }
    });
}

void EncodedFrameDumpNode::dumpFrameToFile(std::shared_ptr<EncodedFrame> frame) {
    if (!frame || !isFileOpen) {
        return;
    }
    
    // 编码帧数据的大小
    uint32_t dataSize = frame->size;
    
    LOGD("EncodedFrameDumpNode: Dumping frame to file: width=%d, height=%d, format=%d, codecType=%d, timestamp=%lld, dataSize=%d", 
         frame->width, frame->height, frame->format, frame->codecType, frame->timestamp, dataSize);
    
    // 验证数据指针不为空
    if (!frame->data || dataSize == 0) {
        LOGE("EncodedFrameDumpNode: Frame data pointer is null or data size is zero");
        return;
    }
    
    try {
        std::lock_guard<std::mutex> lock(fileMutex);
        if (outputFile.is_open()) {
            // 写入帧数据大小
            outputFile.write(reinterpret_cast<const char*>(&dataSize), sizeof(dataSize));
            
            // 写入编码帧数据
            outputFile.write(reinterpret_cast<const char*>(frame->data), dataSize);
            
            // 刷新文件缓冲区
            outputFile.flush();
            
            // 增加已保存帧数计数
            savedFrames++;
            
            LOGD("EncodedFrameDumpNode: Frame saved successfully, total frames: %d", savedFrames.load());
        }
    } catch (const std::exception& e) {
        LOGE("EncodedFrameDumpNode: Exception when writing frame to file: %s", e.what());
    }
}