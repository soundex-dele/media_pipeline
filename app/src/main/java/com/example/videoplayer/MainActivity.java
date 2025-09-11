package com.example.videoplayer;

import androidx.appcompat.app.AppCompatActivity;

import android.annotation.SuppressLint;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.provider.MediaStore;
import android.util.Log;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.widget.Button;
import android.widget.SeekBar;
import android.widget.TextView;

import com.example.videoplayer.databinding.ActivityMainBinding;

public class MainActivity extends AppCompatActivity {

    private static final String TAG = "VideoPlayer";
    private static final int REQUEST_PICK_VIDEO = 1;

    private ActivityMainBinding binding;
    private SurfaceView surfaceView;
    private SurfaceHolder surfaceHolder;
    private Button playButton, pauseButton, stopButton, openButton;
    private SeekBar seekBar;
    private TextView timeText;
    private Handler handler = new Handler();
    private VideoPlayer videoPlayer;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        binding = ActivityMainBinding.inflate(getLayoutInflater());
        setContentView(binding.getRoot());

        // 初始化视频播放器
        initVideoPlayer();
        // 初始化UI组件
        initUI();
    }

    private void initUI() {
        surfaceView = binding.surfaceView;
        playButton = binding.playButton;
        pauseButton = binding.pauseButton;
        stopButton = binding.stopButton;
        openButton = binding.openButton;
        seekBar = binding.seekBar;
        timeText = binding.timeText;

        // 设置SurfaceHolder
        surfaceHolder = surfaceView.getHolder();
        surfaceHolder.addCallback(new SurfaceHolder.Callback() {
            @Override
            public void surfaceCreated(SurfaceHolder holder) {
                // Surface创建时设置给播放器
                if (videoPlayer != null) {
                    videoPlayer.setSurface(holder.getSurface());
                }
            }

            @Override
            public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                // Surface大小改变时更新播放器
                if (videoPlayer != null) {
                    videoPlayer.updateSurfaceSize(width, height);
                }
            }

            @Override
            public void surfaceDestroyed(SurfaceHolder holder) {
                // Surface销毁时通知播放器
                if (videoPlayer != null) {
                    videoPlayer.releaseSurface();
                }
            }
        });

        // 设置按钮点击事件
        playButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                playVideo();
            }
        });

        pauseButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                pauseVideo();
            }
        });

        stopButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                stopVideo();
            }
        });

        openButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                openVideoFile();
            }
        });

        // 设置进度条拖动事件
        seekBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                if (fromUser && videoPlayer != null) {
                    // 用户拖动进度条时，更新播放位置
                    videoPlayer.seekTo(progress);
                }
            }

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) {
                // 开始拖动时停止更新进度
                handler.removeCallbacks(updateProgressRunnable);
            }

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) {
                // 停止拖动时恢复更新进度
                handler.postDelayed(updateProgressRunnable, 100);
            }
        });
    }

    private void initVideoPlayer() {
        videoPlayer = new VideoPlayer();
        videoPlayer.initialize();
        videoPlayer.setOnPlaybackListener(new VideoPlayer.OnPlaybackListener() {
            @Override
            public void onProgressUpdate(int position, int duration) {
                // 此方法已被updateProgressRunnable使用，这里保留以兼容播放器内部通知
            }

            @Override
            public void onDurationChanged(int duration) {
                seekBar.setMax(duration);
                updateTimeText(0, duration);
            }
        });
    }

    private void openVideoFile() {
        Intent intent = new Intent(Intent.ACTION_PICK, MediaStore.Video.Media.EXTERNAL_CONTENT_URI);
        startActivityForResult(intent, REQUEST_PICK_VIDEO);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);

        if (requestCode == REQUEST_PICK_VIDEO && resultCode == RESULT_OK && data != null && videoPlayer != null) {
            Uri videoUri = data.getData();
            String videoPath = getRealPathFromURI(videoUri);
            Log.d(TAG, "Selected video path: " + videoPath);

            // 打开视频文件
            videoPlayer.openVideo(videoPath);
        }
    }

    private String getRealPathFromURI(Uri contentUri) {
        String[] proj = { MediaStore.Video.Media.DATA };
        @SuppressLint("Recycle")
        Cursor cursor = getContentResolver().query(contentUri, proj, null, null, null);
        if (cursor != null && cursor.moveToFirst()) {
            int columnIndex = cursor.getColumnIndexOrThrow(MediaStore.Video.Media.DATA);
            return cursor.getString(columnIndex);
        }
        return contentUri.getPath();
    }

    private void playVideo() {
        if (videoPlayer != null) {
            videoPlayer.play();
            handler.postDelayed(updateProgressRunnable, 100);
        }
    }

    private void pauseVideo() {
        if (videoPlayer != null) {
            videoPlayer.pause();
            handler.removeCallbacks(updateProgressRunnable);
        }
    }

    private void stopVideo() {
        if (videoPlayer != null) {
            videoPlayer.stop();
            handler.removeCallbacks(updateProgressRunnable);
            seekBar.setProgress(0);
        }
    }

    // 更新进度的Runnable
    private Runnable updateProgressRunnable = new Runnable() {
        @Override
        public void run() {
            if (videoPlayer != null) {
                try {
                    int position = videoPlayer.getCurrentPosition();
                    int duration = videoPlayer.getDuration();
                    seekBar.setProgress(position);
                    updateTimeText(position, duration);
                    handler.postDelayed(this, 100);
                } catch (Exception e) {
                    Log.e(TAG, "Error updating progress: " + e.getMessage());
                }
            }
        }
    };

    // 更新时间显示
    private void updateTimeText(int position, int duration) {
        String positionStr = VideoPlayer.formatTime(position);
        String durationStr = VideoPlayer.formatTime(duration);
        timeText.setText(positionStr + " / " + durationStr);
    }

    @Override
    protected void onPause() {
        super.onPause();
        pauseVideo();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (videoPlayer != null) {
            videoPlayer.release();
            videoPlayer = null;
        }
        handler.removeCallbacks(updateProgressRunnable);
    }
}