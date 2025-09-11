package com.example.videoplayer;

import android.media.MediaCodec;
import android.media.MediaFormat;
import android.util.Log;

import java.nio.ByteBuffer;

public class Utils {
    private static final String TAG = "VideoPlayer-Utils";

    /**
     * 创建MediaCodec解码器
     * @param codecName 编解码器名称
     * @return MediaCodec对象
     */
    public static MediaCodec createMediaCodec(String codecName) {
        try {
            MediaCodec mediaCodec = MediaCodec.createDecoderByType(codecName);
            Log.d(TAG, "MediaCodec created: " + codecName);
            return mediaCodec;
        } catch (Exception e) {
            Log.e(TAG, "Failed to create MediaCodec: " + e.getMessage());
            e.printStackTrace();
            return null;
        }
    }

    /**
     * 配置MediaCodec
     * @param mediaCodec MediaCodec对象
     * @param width 视频宽度
     * @param height 视频高度
     * @param csd0 配置数据0
     * @param csd1 配置数据1
     * @return 是否配置成功
     */
    public static boolean configureMediaCodec(Object mediaCodec, int width, int height, byte[] csd0, byte[] csd1) {
        try {
            if (!(mediaCodec instanceof MediaCodec)) {
                Log.e(TAG, "mediaCodec is not instance of MediaCodec");
                return false;
            }

            MediaCodec codec = (MediaCodec) mediaCodec;
            MediaFormat format = MediaFormat.createVideoFormat("video/avc", width, height);

            // 设置CSD数据
            if (csd0 != null) {
                format.setByteBuffer("csd-0", ByteBuffer.wrap(csd0));
            }
            if (csd1 != null) {
                format.setByteBuffer("csd-1", ByteBuffer.wrap(csd1));
            }

            // 配置MediaCodec
            codec.configure(format, null, null, 0); // 解码模式
            Log.d(TAG, "MediaCodec configured: " + width + "x" + height);
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Failed to configure MediaCodec: " + e.getMessage());
            e.printStackTrace();
            return false;
        }
    }

    /**
     * 启动MediaCodec
     * @param mediaCodec MediaCodec对象
     */
    public static void startMediaCodec(Object mediaCodec) {
        try {
            if (mediaCodec instanceof MediaCodec) {
                ((MediaCodec) mediaCodec).start();
                Log.d(TAG, "MediaCodec started");
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to start MediaCodec: " + e.getMessage());
            e.printStackTrace();
        }
    }

    /**
     * 停止MediaCodec
     * @param mediaCodec MediaCodec对象
     */
    public static void stopMediaCodec(Object mediaCodec) {
        try {
            if (mediaCodec instanceof MediaCodec) {
                ((MediaCodec) mediaCodec).stop();
                Log.d(TAG, "MediaCodec stopped");
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to stop MediaCodec: " + e.getMessage());
            e.printStackTrace();
        }
    }

    /**
     * 释放MediaCodec资源
     * @param mediaCodec MediaCodec对象
     */
    public static void releaseMediaCodec(Object mediaCodec) {
        try {
            if (mediaCodec instanceof MediaCodec) {
                ((MediaCodec) mediaCodec).release();
                Log.d(TAG, "MediaCodec released");
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to release MediaCodec: " + e.getMessage());
            e.printStackTrace();
        }
    }

    /**
     * 获取可用的输入缓冲区索引
     * @param mediaCodec MediaCodec对象
     * @param timeoutUs 超时时间（微秒）
     * @return 输入缓冲区索引，如果超时返回-1
     */
    public static int dequeueInputBuffer(Object mediaCodec, long timeoutUs) {
        try {
            if (mediaCodec instanceof MediaCodec) {
                return ((MediaCodec) mediaCodec).dequeueInputBuffer(timeoutUs);
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to dequeue input buffer: " + e.getMessage());
            e.printStackTrace();
        }
        return -1;
    }

    /**
     * 将数据送入输入缓冲区
     * @param mediaCodec MediaCodec对象
     * @param index 缓冲区索引
     * @param data 输入数据
     * @param offset 数据偏移量
     * @param size 数据大小
     * @param presentationTimeUs 时间戳
     * @param flags 标志位
     */
    public static void queueInputBuffer(Object mediaCodec, int index, byte[] data, int offset, int size, int presentationTimeUs, int flags) {
        try {
            if (mediaCodec instanceof MediaCodec && data != null && index >= 0) {
                MediaCodec codec = (MediaCodec) mediaCodec;
                ByteBuffer buffer = codec.getInputBuffer(index);
                if (buffer != null) {
                    buffer.clear();
                    buffer.put(data, offset, size);
                    codec.queueInputBuffer(index, 0, size, presentationTimeUs, flags);
                }
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to queue input buffer: " + e.getMessage());
            e.printStackTrace();
        }
    }

    /**
     * 获取解码后的输出缓冲区索引
     * @param mediaCodec MediaCodec对象
     * @param timeoutUs 超时时间（微秒）
     * @return 输出缓冲区索引，如果超时返回-1
     */
    public static int dequeueOutputBuffer(Object mediaCodec, long timeoutUs) {
        try {
            if (mediaCodec instanceof MediaCodec) {
                MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
                int index = ((MediaCodec) mediaCodec).dequeueOutputBuffer(info, timeoutUs);
                return index;
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to dequeue output buffer: " + e.getMessage());
            e.printStackTrace();
        }
        return -1;
    }

    /**
     * 获取输出缓冲区数据
     * @param mediaCodec MediaCodec对象
     * @param index 缓冲区索引
     * @return 缓冲区数据
     */
    public static byte[] getOutputBuffer(Object mediaCodec, int index) {
        try {
            if (mediaCodec instanceof MediaCodec && index >= 0) {
                MediaCodec codec = (MediaCodec) mediaCodec;
                ByteBuffer buffer = codec.getOutputBuffer(index);
                if (buffer != null) {
                    byte[] data = new byte[buffer.remaining()];
                    buffer.get(data);
                    return data;
                }
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to get output buffer: " + e.getMessage());
            e.printStackTrace();
        }
        return null;
    }

    /**
     * 释放输出缓冲区
     * @param mediaCodec MediaCodec对象
     * @param index 缓冲区索引
     * @param render 是否渲染
     */
    public static void releaseOutputBuffer(Object mediaCodec, int index, boolean render) {
        try {
            if (mediaCodec instanceof MediaCodec && index >= 0) {
                ((MediaCodec) mediaCodec).releaseOutputBuffer(index, render);
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to release output buffer: " + e.getMessage());
            e.printStackTrace();
        }
    }
}