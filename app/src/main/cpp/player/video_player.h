#ifndef VIDEOPLAYER_VIDEO_PLAYER_H
#define VIDEOPLAYER_VIDEO_PLAYER_H

#include <string>
#include <sys/stat.h>

// 视频播放器类
class VideoPlayer {
public:
    // 构造函数
    VideoPlayer();

    // 析构函数
    ~VideoPlayer();

    // 打开视频文件
    bool open(const std::string& path);

    // 关闭视频文件
    void close();

    // 播放视频
    void play();

    // 暂停视频
    void pause();

    // 停止视频
    void stop();

    // 设置视频播放位置
    void setPosition(int position);

    // 获取视频播放位置
    int getPosition();

    // 获取视频总时长
    int getDuration();

private:
    // 视频文件路径
    std::string path;

    // 视频文件句柄
    int fd;

    // 视频文件信息
    struct stat stat;
};

#endif //VIDEOPLAYER_VIDEO_PLAYER_H
