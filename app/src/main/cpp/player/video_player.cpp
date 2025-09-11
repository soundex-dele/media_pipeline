
#include "video_player.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <thread>
#include <chrono>
#include "pipeline/logger.h"


VideoPlayer::VideoPlayer() {
    LOGD("VideoPlayer constructor");
    fd = -1;
}

VideoPlayer::~VideoPlayer() {
    LOGD("VideoPlayer destructor");
    close();
}

bool VideoPlayer::open(const std::string& videoPath) {
    LOGD("Opening video file: %s", videoPath.c_str());
    
    // 关闭之前可能打开的文件
    close();
    
    // 保存文件路径
    this->path = videoPath;
    
    // 打开文件
    fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        LOGE("Failed to open video file: %s", path.c_str());
        return false;
    }
    
    // 获取文件信息
    if (::fstat(fd, &this->stat) < 0) {
        LOGE("Failed to get file stats");
        close();
        return false;
    }
    
    LOGD("Video file opened successfully, size: %lld bytes", (long long)this->stat.st_size);
    return true;
}

void VideoPlayer::close() {
    if (fd >= 0) {
        LOGD("Closing video file: %s", path.c_str());
        ::close(fd);
        fd = -1;
        path.clear();
    }
}

int VideoPlayer::getDuration() {
    // 这里简化处理，返回文件大小作为时长（毫秒）
    // 在实际应用中，应该解析视频文件获取真实时长
    return static_cast<int>(stat.st_size / 1024); // 假设1KB大约等于1ms
}

int VideoPlayer::getPosition() {
    if (fd < 0) {
        return 0;
    }
    
    // 获取当前文件指针位置
    off_t pos = lseek(fd, 0, SEEK_CUR);
    if (pos < 0) {
        LOGE("Failed to get file position");
        return 0;
    }
    
    // 同样简化处理，将文件位置转换为毫秒
    return static_cast<int>(pos / 1024); // 假设1KB大约等于1ms
}

void VideoPlayer::setPosition(int position) {
    if (fd < 0) {
        LOGE("No video file opened");
        return;
    }
    
    // 将毫秒转换为文件位置
    off_t pos = static_cast<off_t>(position) * 1024; // 假设1ms大约等于1KB
    
    // 确保不超过文件大小
    if (pos > stat.st_size) {
        pos = stat.st_size;
    }
    
    // 移动文件指针
    if (lseek(fd, pos, SEEK_SET) < 0) {
        LOGE("Failed to seek to position: %d", position);
    } else {
        LOGD("Seek to position: %d (file offset: %lld)", position, (long long)pos);
    }
}

void VideoPlayer::play() {
    LOGD("Play video");
    // 这里只是简单的模拟播放
    // 在实际应用中，应该使用媒体解码库来解码和播放视频
}

void VideoPlayer::pause() {
    LOGD("Pause video");
    // 这里只是简单的模拟暂停
    // 在实际应用中，应该暂停媒体解码和渲染
}

void VideoPlayer::stop() {
    LOGD("Stop video");
    // 重置播放位置到开始
    if (fd >= 0) {
        lseek(fd, 0, SEEK_SET);
    }
}
