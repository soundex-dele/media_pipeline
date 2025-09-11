package com.example.videoplayer;

/**
 * JNI接口封装类，负责与原生代码交互
 */
public class VideoPlayerJni {
    // 加载原生库
    static {
        System.loadLibrary("videoplayer");
    }

    // JNI方法
    public native String stringFromJNI();
    public native void initVideoPlayer();
    public native boolean openVideoNative(String path);
    public native void playVideoNative();
    public native void pauseVideoNative();
    public native void stopVideoNative();
    public native void seekToNative(int position);
    public native int getPositionNative();
    public native int getDurationNative();
    public native void setSurfaceNative(Object surface);
    public native void updateSurfaceSizeNative(int width, int height);
    public native void releaseSurfaceNative();
    public native void releaseVideoPlayerNative();
}
