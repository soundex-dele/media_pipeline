package com.example.videoplayer;

import android.os.Handler;
import android.util.Log;
import android.view.Surface;

/**
 * 视频播放器核心类，封装播放控制逻辑
 */
public class VideoPlayer {
    private static final String TAG = "VideoPlayer";
    private VideoPlayerJni jniInterface;
    private Handler handler;
    private String currentVideoPath = null;
    private boolean isPlaying = false;
    private OnPlaybackListener playbackListener;

    // 播放状态监听器接口
    public interface OnPlaybackListener {
        void onProgressUpdate(int position, int duration);
        void onDurationChanged(int duration);
    }

    public VideoPlayer() {
        jniInterface = new VideoPlayerJni();
        handler = new Handler();
    }

    /**
     * 设置播放状态监听器
     */
    public void setOnPlaybackListener(OnPlaybackListener listener) {
        this.playbackListener = listener;
    }

    /**
     * 初始化播放器
     */
    public void initialize() {
        jniInterface.initVideoPlayer();
        Log.d(TAG, "Player initialized");
    }

    /**
     * 打开视频文件
     * @param path 视频文件路径
     * @return 是否成功打开
     */
    public boolean openVideo(String path) {
        currentVideoPath = path;
        boolean opened = jniInterface.openVideoNative(path);
        if (opened && playbackListener != null) {
            int duration = getDuration();
            playbackListener.onDurationChanged(duration);
            Log.d(TAG, "Video duration: " + duration + "ms");
        }
        return opened;
    }

    /**
     * 播放视频
     */
    public void play() {
        if (currentVideoPath != null) {
            jniInterface.playVideoNative();
            isPlaying = true;
            handler.postDelayed(updateProgressRunnable, 100);
            Log.d(TAG, "Video started playing");
        }
    }

    /**
     * 暂停视频
     */
    public void pause() {
        jniInterface.pauseVideoNative();
        isPlaying = false;
        handler.removeCallbacks(updateProgressRunnable);
        Log.d(TAG, "Video paused");
    }

    /**
     * 停止视频
     */
    public void stop() {
        jniInterface.stopVideoNative();
        isPlaying = false;
        handler.removeCallbacks(updateProgressRunnable);
        if (playbackListener != null && currentVideoPath != null) {
            playbackListener.onProgressUpdate(0, getDuration());
        }
        Log.d(TAG, "Video stopped");
    }

    /**
     * 跳转到指定位置
     * @param position 位置（毫秒）
     */
    public void seekTo(int position) {
        jniInterface.seekToNative(position);
        Log.d(TAG, "Seek to position: " + position);
    }

    /**
     * 获取当前播放位置
     * @return 位置（毫秒）
     */
    public int getCurrentPosition() {
        return jniInterface.getPositionNative();
    }

    /**
     * 获取视频总时长
     * @return 时长（毫秒）
     */
    public int getDuration() {
        return jniInterface.getDurationNative();
    }

    /**
     * 设置播放表面
     * @param surface 播放表面
     */
    public void setSurface(Surface surface) {
        jniInterface.setSurfaceNative(surface);
        Log.d(TAG, "Surface set");
    }

    /**
     * 更新表面尺寸
     * @param width 宽度
     * @param height 高度
     */
    public void updateSurfaceSize(int width, int height) {
        jniInterface.updateSurfaceSizeNative(width, height);
        Log.d(TAG, "Surface size updated: " + width + "x" + height);
    }

    /**
     * 释放表面资源
     */
    public void releaseSurface() {
        jniInterface.releaseSurfaceNative();
        Log.d(TAG, "Surface released");
    }

    /**
     * 释放播放器资源
     */
    public void release() {
        stop();
        jniInterface.releaseVideoPlayerNative();
        handler.removeCallbacks(updateProgressRunnable);
        currentVideoPath = null;
        Log.d(TAG, "Player released");
    }

    /**
     * 更新进度的Runnable
     */
    private Runnable updateProgressRunnable = new Runnable() {
        @Override
        public void run() {
            if (isPlaying && currentVideoPath != null && playbackListener != null) {
                int position = getCurrentPosition();
                int duration = getDuration();
                playbackListener.onProgressUpdate(position, duration);
                handler.postDelayed(this, 100);
            }
        }
    };

    /**
     * 格式化时间
     * @param milliseconds 毫秒数
     * @return 格式化的时间字符串（mm:ss）
     */
    public static String formatTime(int milliseconds) {
        int seconds = milliseconds / 1000;
        int minutes = seconds / 60;
        seconds = seconds % 60;
        return String.format("%02d:%02d", minutes, seconds);
    }
}
