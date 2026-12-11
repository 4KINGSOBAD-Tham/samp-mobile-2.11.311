package com.kurdish.roleplay.launcher;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.pm.ActivityInfo;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.util.Log;
import android.view.WindowManager;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;
import androidx.constraintlayout.widget.ConstraintLayout;
import androidx.core.content.FileProvider;

import com.joom.paranoid.Obfuscate;
import com.kurdish.roleplay.R;
import com.kurdish.roleplay.launcher.util.Config;

import java.io.File;
import java.util.Locale;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

@Obfuscate
public class UpdateActivity extends AppCompatActivity {
    public Messenger mMessenger = new Messenger(new IncomingHandler());
    public Messenger mService;
    boolean isBind = false;
    private UpdateMode mUpdateMode = UpdateMode.Undefined;
    public int mGpuType;

    private File mGameApk;
    boolean mIsStartingUpdate = false;
    private boolean mIsBind;
    private boolean mHasStartedService = false;

    private TextView tvTitle;
    private TextView tvFileName;
    private TextView tvFileCount;
    private TextView tvDownloadSize;
    private TextView tvPercent;
    private ProgressBar progressBar;

    public enum UpdateMode {
        Undefined,
        GameDataUpdate,
        GameUpdate,
        FullGameDownload
    }

    public enum GameStatus {
        Unknown,
        GameUpdateRequired,
        UpdateRequired,
        Updated
    }

    public enum UpdateStatus {
        Undefined,
        CheckUpdate,
        CheckFiles,
        DownloadGame,
        DownloadGameData
    }

    public enum eGPUType {
        DXT,
        PVR,
        ETC
    }

    class IncomingHandler extends Handler {
        @Override
        public void handleMessage(Message msg) {
            if (msg.what == 4) {
                String rawStatus = msg.getData().getString("status", "");
                if (rawStatus.isEmpty()) return;
                UpdateStatus status = UpdateStatus.valueOf(rawStatus);

                if (status == UpdateStatus.DownloadGameData) {
                    long total = Math.max(1L, msg.getData().getLong("total"));
                    long current = Math.max(0L, msg.getData().getLong("current"));
                    long curFile = msg.getData().getLong("currentfile");
                    long totalFiles = msg.getData().getLong("totalfiles");
                    String fname = msg.getData().getString("filename", "กำลังดาวน์โหลด...");

                    int scaled = (int) Math.min(1000L, (current * 1000L) / total);
                    int pct = Math.min(100, (int) ((current * 100L) / total));

                    tvTitle.setText("กำลังอัพเดทไฟล์มอด...");
                    tvFileName.setText(fname);
                    tvFileCount.setText("ไฟล์ที่ " + curFile + " / " + totalFiles);
                    tvDownloadSize.setText(formatMb(current) + " / " + formatMb(total));
                    tvPercent.setText(pct + "%");
                    progressBar.setIndeterminate(false);
                    progressBar.setMax(1000);
                    progressBar.setProgress(scaled);
                } else if (status == UpdateStatus.CheckUpdate) {
                    long total = Math.max(1L, msg.getData().getLong("total"));
                    long current = Math.max(0L, msg.getData().getLong("current"));
                    boolean unpacking = msg.getData().getBoolean("unpacking", false);
                    String fname = msg.getData().getString("filename", "");
                    if (unpacking && !fname.isEmpty()) {
                        tvTitle.setText("กำลังติดตั้งไฟล์มอด (Unpacking)...");
                        tvFileName.setText(fname);
                        int scaled = (int) Math.min(1000L, (current * 1000L) / total);
                        int pct = Math.min(100, (int) ((current * 100L) / total));
                        tvPercent.setText(pct + "%");
                        progressBar.setIndeterminate(false);
                        progressBar.setMax(1000);
                        progressBar.setProgress(scaled);
                    } else if (!fname.isEmpty()) {
                        tvFileName.setText(fname);
                        int scaled = (int) Math.min(1000L, (current * 1000L) / total);
                        progressBar.setIndeterminate(false);
                        progressBar.setMax(1000);
                        progressBar.setProgress(scaled);
                    } else {
                        tvTitle.setText("กำลังตรวจสอบรายการอัพเดท...");
                        progressBar.setIndeterminate(true);
                    }
                } else if (status == UpdateStatus.DownloadGame) {
                    long total = Math.max(1L, msg.getData().getLong("total"));
                    long current = Math.max(0L, msg.getData().getLong("current"));
                    int scaled = (int) Math.min(1000L, (current * 1000L) / total);
                    int pct = Math.min(100, (int) ((current * 100L) / total));

                    tvTitle.setText("กำลังดาวน์โหลด APK เวอร์ชันใหม่...");
                    tvFileName.setText(msg.getData().getString("filename", "update.apk"));
                    tvFileCount.setText("ตัวติดตั้งเกม (APK)");
                    tvDownloadSize.setText(formatMb(current) + " / " + formatMb(total));
                    tvPercent.setText(pct + "%");
                    progressBar.setIndeterminate(false);
                    progressBar.setMax(1000);
                    progressBar.setProgress(scaled);
                } else if (!mIsStartingUpdate && mUpdateMode == UpdateMode.GameDataUpdate) {
                    Message obtain2 = Message.obtain(null, 1);
                    obtain2.replyTo = mMessenger;
                    try {
                        mService.send(obtain2);
                    } catch (RemoteException e6) {
                        e6.printStackTrace();
                    }
                    mIsStartingUpdate = true;
                }
            } else if (msg.what == 2) {
                if (msg.getData().getBoolean("status", false)) {
                    String apkPath = msg.getData().getString("apkPath", "");
                    if (!apkPath.isEmpty()) {
                        mGameApk = new File(apkPath);
                    }
                    if (mGameApk == null || !mGameApk.exists()) {
                        Toast.makeText(UpdateActivity.this, "ไม่พบไฟล์ติดตั้ง APK", Toast.LENGTH_SHORT).show();
                        returnToMain();
                    } else {
                        tvTitle.setText("ดาวน์โหลดเสร็จสิ้น กำลังเปิดติดตั้ง...");
                        tvPercent.setText("100%");
                        progressBar.setIndeterminate(false);
                        progressBar.setProgress(1000);
                        requestInstallGame();
                    }
                }
            } else if (msg.what == 1) {
                tvTitle.setText("อัพเดทไฟล์มอดเสร็จสมบูรณ์!");
                tvPercent.setText("100%");
                progressBar.setIndeterminate(false);
                progressBar.setProgress(1000);
                returnToMain();
            } else if (msg.what == 5) {
                String statusStr = msg.getData().getString("status", "");
                String reason = msg.getData().getString("reason", "");
                if (GameStatus.Unknown.name().equals(statusStr)) {
                    String toastMsg = (reason != null && !reason.isEmpty())
                            ? reason
                            : "ไม่สามารถเชื่อมต่อเซิร์ฟเวอร์อัพเดทได้";
                    Toast.makeText(UpdateActivity.this, toastMsg, Toast.LENGTH_LONG).show();
                    returnToMain();
                } else if (GameStatus.Updated.name().equals(statusStr) && mUpdateMode == UpdateMode.GameDataUpdate) {
                    returnToMain();
                }
            }
        }
    }

    private String formatMb(long bytes) {
        return String.format(Locale.US, "%.1f MB", bytes / 1048576.0);
    }

    private void returnToMain() {
        Intent intent = new Intent(UpdateActivity.this, MainActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        startActivity(intent);
        overridePendingTransition(R.anim.fade_in, R.anim.fade_out);
        finish();
    }

    void requestInstallGame() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            if (!getPackageManager().canRequestPackageInstalls()) {
                Toast.makeText(this, "กรุณาอนุญาตติดตั้งแอปจากแหล่งที่ไม่รู้จัก", Toast.LENGTH_LONG).show();
                Intent intent = new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.parse("package:" + getPackageName()));
                startActivityForResult(intent, 1234);
                return;
            }
        }

        Uri apkUri;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.N) {
            apkUri = FileProvider.getUriForFile(
                    this,
                    getPackageName() + ".provider",
                    mGameApk
            );
        } else {
            apkUri = Uri.fromFile(mGameApk);
        }

        Intent intent = new Intent(Intent.ACTION_VIEW);
        intent.setDataAndType(apkUri, "application/vnd.android.package-archive");
        intent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
        try {
            startActivity(intent);
        } catch (Exception e) {
            Toast.makeText(this, "ไม่สามารถเปิดหน้าติดตั้ง APK ได้: " + e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, @Nullable Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == 1234) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && getPackageManager().canRequestPackageInstalls()) {
                if (mGameApk != null && mGameApk.exists()) {
                    requestInstallGame();
                } else {
                    Toast.makeText(this, "ไม่พบไฟล์ติดตั้ง APK กรุณาลองใหม่", Toast.LENGTH_SHORT).show();
                    returnToMain();
                }
            } else {
                Toast.makeText(this, "ยังไม่ได้อนุญาตสิทธิ์ติดตั้ง APK", Toast.LENGTH_SHORT).show();
                returnToMain();
            }
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,
                WindowManager.LayoutParams.FLAG_FULLSCREEN);
        setContentView(R.layout.activity_update);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        Config.currentContext = this;

        tvTitle = findViewById(R.id.installation_text);
        tvFileName = findViewById(R.id.fileName);
        tvFileCount = findViewById(R.id.fileCount);
        tvDownloadSize = findViewById(R.id.tvDownloadSize);
        tvPercent = findViewById(R.id.fileProgressPercent);
        progressBar = findViewById(R.id.download_progress);

        findViewById(R.id.btnCancelUpdate).setOnClickListener(v -> returnToMain());

        String modeExtra = getIntent().getStringExtra("mode");
        mUpdateMode = (modeExtra != null) ? UpdateMode.valueOf(modeExtra) : UpdateMode.GameDataUpdate;

        if (mUpdateMode == UpdateMode.GameUpdate) {
            tvTitle.setText("กำลังเตรียมดาวน์โหลด APK ใหม่...");
            tvFileName.setText("update.apk");
            tvFileCount.setText("ตัวติดตั้งเกม (APK)");
        } else if (mUpdateMode == UpdateMode.FullGameDownload) {
            tvTitle.setText("กำลังเตรียมดาวน์โหลดตัวเกมเต็ม...");
            tvFileName.setText("4kingoflegend.zip");
            tvFileCount.setText("ตัวเกมเต็ม (Full Game)");
        } else {
            tvTitle.setText("กำลังตรวจสอบไฟล์มอด...");
        }

        GLSurfaceView.Renderer mGlRenderer = new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl10, EGLConfig eglConfig) {
                String glExt = gl10.glGetString(GL10.GL_EXTENSIONS);
                if (glExt != null && glExt.contains("GL_IMG_texture_compression_pvrtc")) {
                    mGpuType = 3;
                } else if (glExt != null && (glExt.contains("GL_EXT_texture_compression_dxt1")
                        || glExt.contains("GL_EXT_texture_compression_s3tc")
                        || glExt.contains("GL_AMD_compressed_ATC_texture"))) {
                    mGpuType = 1;
                } else {
                    mGpuType = 2;
                }

                runOnUiThread(() -> {
                    if (mHasStartedService) return;
                    mHasStartedService = true;
                    if (mService == null) {
                        Intent intent = new Intent(UpdateActivity.this, UpdateService.class);
                        mIsBind = bindService(intent, serviceConnection, Context.BIND_AUTO_CREATE);
                    } else if (mUpdateMode == UpdateMode.GameDataUpdate) {
                        sendServiceMsg(7);
                    } else if (mUpdateMode == UpdateMode.GameUpdate) {
                        sendServiceMsg(2);
                    } else if (mUpdateMode == UpdateMode.FullGameDownload) {
                        sendServiceMsg(9);
                    }
                });
            }

            @Override
            public void onSurfaceChanged(GL10 gl10, int i, int i1) {}

            @Override
            public void onDrawFrame(GL10 gl10) {}
        };

        ConstraintLayout gpuLayout = findViewById(R.id.gpu);
        GLSurfaceView mGlSurfaceView = new GLSurfaceView(this);
        mGlSurfaceView.setRenderer(mGlRenderer);
        gpuLayout.addView(mGlSurfaceView);
    }

    private void sendServiceMsg(int what) {
        if (mService == null) return;
        Message obtain = Message.obtain(null, what);
        obtain.getData().putInt("gputype", mGpuType);
        obtain.replyTo = mMessenger;
        try {
            mService.send(obtain);
        } catch (RemoteException e) {
            e.printStackTrace();
        }
    }

    private final ServiceConnection serviceConnection = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName componentName, IBinder iBinder) {
            mService = new Messenger(iBinder);
            if (mUpdateMode == UpdateMode.GameDataUpdate) {
                sendServiceMsg(7);
            } else if (mUpdateMode == UpdateMode.GameUpdate) {
                sendServiceMsg(2);
            } else if (mUpdateMode == UpdateMode.FullGameDownload) {
                sendServiceMsg(9);
            }
            isBind = true;
        }

        @Override
        public void onServiceDisconnected(ComponentName componentName) {
            mService = null;
            isBind = false;
        }
    };

    @Override
    public void onDestroy() {
        super.onDestroy();
        if (mIsBind) {
            unbindService(serviceConnection);
            mIsBind = false;
        }
    }

    @Override
    public void onBackPressed() {
        returnToMain();
    }
}
