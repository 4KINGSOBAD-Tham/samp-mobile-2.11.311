package com.kurdish.roleplay.launcher;

import android.app.Service;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.text.TextUtils;
import android.util.Log;

import com.android.volley.toolbox.StringRequest;
import com.android.volley.toolbox.Volley;
import com.downloader.Error;
import com.downloader.OnDownloadListener;
import com.downloader.PRDownloader;
import com.downloader.PRDownloaderConfig;
import com.joom.paranoid.Obfuscate;
import com.kurdish.roleplay.launcher.util.GameStorage;

import org.json.JSONObject;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

@Obfuscate
public class UpdateService extends Service {

    public static final String PATCH_JSON_URL = "http://154.197.69.97/patch.json";
    public static final String DEFAULT_GAME_URL = "http://154.197.69.97/4kingoflegend.zip";
    public static final String PREFS_NAME = "4kings_patch_prefs";
    public static final String KEY_LOCAL_PATCH_VERSION = "local_patch_version";

    Messenger mMessenger;
    Messenger mActivityMessenger;
    IncomingHandler mInHandler;

    public UpdateActivity.GameStatus mGameStatus = UpdateActivity.GameStatus.Unknown;
    public UpdateActivity.UpdateStatus mUpdateStatus = UpdateActivity.UpdateStatus.Undefined;

    public boolean mDownloadingStatus = false;

    public String mUpdateGameURL = "";
    public int mUpdateVersion = 0;

    public int mRemotePatchVersion = 0;
    public String mRemotePatchUrl = "";
    private String mLastError = "";

    public int mGpuType = 0;

    @Override
    public void onCreate() {
        super.onCreate();
        HandlerThread handlerThread = new HandlerThread("ServiceStartArguments", 10);
        handlerThread.start();
        PRDownloader.initialize(getApplicationContext(), PRDownloaderConfig.newBuilder()
                .setDatabaseEnabled(true)
                .setReadTimeout(30000)
                .setConnectTimeout(30000)
                .build());
        mInHandler = new IncomingHandler(handlerThread.getLooper());
        mMessenger = new Messenger(mInHandler);
    }

    @Override
    public IBinder onBind(Intent intent) {
        return mMessenger.getBinder();
    }

    class IncomingHandler extends Handler {
        public IncomingHandler(Looper looper) {
            super(looper);
        }

        @Override
        public void handleMessage(Message msg) {
            mActivityMessenger = msg.replyTo;
            if (msg.what == 0 || msg.what == 7 || msg.what == 8) {
                mGpuType = msg.getData().getInt("gputype");
                startUpdating();
            } else if (msg.what == 1) {
                startGameUpdateChecking();
            } else if (msg.what == 2) {
                updateGame();
            } else if (msg.what == 9) {
                startFullGameDownload();
            } else if (msg.what == 4) {
                sendStatusMessage(4, "status", mUpdateStatus.name());
            } else if (msg.what == 5) {
                sendStatusMessage(5, "status", mGameStatus.name());
            }
        }
    }

    private void sendStatusMessage(int what, String key, String value) {
        if (mActivityMessenger == null) return;
        Message obtain = Message.obtain(mInHandler, what);
        obtain.getData().putString(key, value);
        obtain.replyTo = mMessenger;
        try {
            mActivityMessenger.send(obtain);
        } catch (RemoteException e) {
            e.printStackTrace();
        }
    }

    void startUpdating() {
        setUpdateStatus(UpdateActivity.UpdateStatus.CheckUpdate);
        Volley.newRequestQueue(getApplicationContext()).add(new StringRequest(PATCH_JSON_URL, response -> {
            try {
                JSONObject json = new JSONObject(response);
                mRemotePatchVersion = json.optInt("patch_version", 0);
                mRemotePatchUrl = json.optString("patch_url", "");
                mUpdateVersion = json.optInt("apk_version_code", 0);
                mUpdateGameURL = json.optString("apk_url", "");

                int localPatch = getSharedPreferences(PREFS_NAME, MODE_PRIVATE)
                        .getInt(KEY_LOCAL_PATCH_VERSION, 0);

                if (mRemotePatchVersion > localPatch && isHttpUrl(mRemotePatchUrl)) {
                    mGameStatus = UpdateActivity.GameStatus.UpdateRequired;
                } else if (isGameUpdateExists() && isHttpUrl(mUpdateGameURL)) {
                    mGameStatus = UpdateActivity.GameStatus.GameUpdateRequired;
                } else {
                    mGameStatus = UpdateActivity.GameStatus.Updated;
                }
                setUpdateStatus(UpdateActivity.UpdateStatus.Undefined);
            } catch (Exception e) {
                e.printStackTrace();
                handleUnavailableUpdateConfig("patch.json parse error");
            }
        }, error -> {
            Log.d("UpdateService", "error " + error.toString());
            handleUnavailableUpdateConfig("patch.json network error");
        }));
    }

    public void startFullGameDownload() {
        String gameUrl = DEFAULT_GAME_URL;
        HttpURLConnection conn = null;
        BufferedReader reader = null;
        try {
            URL url = new URL(PATCH_JSON_URL);
            conn = (HttpURLConnection) url.openConnection();
            conn.setConnectTimeout(8000);
            conn.setReadTimeout(8000);
            conn.connect();
            if (conn.getResponseCode() == 200) {
                reader = new BufferedReader(new InputStreamReader(conn.getInputStream()));
                StringBuilder sb = new StringBuilder();
                String line;
                while ((line = reader.readLine()) != null) {
                    sb.append(line);
                }
                JSONObject cfg = new JSONObject(sb.toString());
                String u = cfg.optString("game_url", "");
                if (isHttpUrl(u)) {
                    gameUrl = u;
                }
            }
        } catch (Exception ignored) {
        } finally {
            try { if (reader != null) reader.close(); } catch (IOException ignored) {}
            if (conn != null) conn.disconnect();
        }

        File dlDir = GameStorage.getDownloadDirectory(this);
        String zipName = "4kingoflegend.zip";
        File zipFile = new File(dlDir, zipName);
        if (zipFile.exists()) {
            zipFile.delete();
        }

        mDownloadingStatus = true;
        final long[] lastUpdate = {0L};
        final boolean[] downloadOk = {false};

        PRDownloader.download(gameUrl, dlDir.getAbsolutePath(), zipName)
                .build()
                .setOnProgressListener(progress -> {
                    if (System.currentTimeMillis() - lastUpdate[0] > 100) {
                        lastUpdate[0] = System.currentTimeMillis();
                        if (mActivityMessenger != null) {
                            Message obtain = Message.obtain(mInHandler, 4);
                            obtain.getData().putString("status", UpdateActivity.UpdateStatus.DownloadGameData.name());
                            obtain.getData().putBoolean("withProgress", true);
                            obtain.getData().putLong("current", progress.currentBytes);
                            obtain.getData().putLong("total", Math.max(1L, progress.totalBytes));
                            obtain.getData().putString("filename", "ตัวเกมเต็ม (4kingoflegend.zip)");
                            obtain.getData().putLong("totalfiles", 1);
                            obtain.getData().putLong("currentfile", 1);
                            try {
                                mActivityMessenger.send(obtain);
                            } catch (RemoteException e) {
                                e.printStackTrace();
                            }
                        }
                    }
                })
                .start(new OnDownloadListener() {
                    @Override
                    public void onDownloadComplete() {
                        downloadOk[0] = true;
                        mDownloadingStatus = false;
                    }

                    @Override
                    public void onError(Error error) {
                        downloadOk[0] = false;
                        mDownloadingStatus = false;
                    }
                });

        while (mDownloadingStatus) {
            try {
                Thread.sleep(30);
            } catch (InterruptedException e) {
                e.printStackTrace();
            }
        }

        if (!downloadOk[0] || !zipFile.exists()) {
            handleUnavailableUpdateConfig("ไม่สามารถดาวน์โหลดตัวเกมเต็มได้ กรุณาเช็คอินเทอร์เน็ต");
            return;
        }

        boolean extracted = extractPatchZip(zipFile);
        if (zipFile.exists()) {
            zipFile.delete();
        }

        if (!extracted) {
            handleUnavailableUpdateConfig(mLastError.isEmpty() ? "แตกไฟล์ตัวเกมไม่สำเร็จ" : mLastError);
            return;
        }

        notifyModUpdateFinished();
    }

    public void startGameUpdateChecking() {
        int localPatch = getSharedPreferences(PREFS_NAME, MODE_PRIVATE)
                .getInt(KEY_LOCAL_PATCH_VERSION, 0);
        if (mRemotePatchVersion > localPatch && isHttpUrl(mRemotePatchUrl)) {
            setUpdateStatus(UpdateActivity.UpdateStatus.DownloadGameData);
            downloadAndExtractPatchZip(mRemotePatchUrl, mRemotePatchVersion);
            return;
        }
        notifyModUpdateFinished();
    }

    private void notifyModUpdateFinished() {
        if (mActivityMessenger == null) return;
        Message obtain = Message.obtain(mInHandler, 1);
        obtain.getData().putBoolean("status", true);
        obtain.replyTo = mMessenger;
        try {
            mActivityMessenger.send(obtain);
        } catch (RemoteException e) {
            e.printStackTrace();
        }
    }

    private void downloadAndExtractPatchZip(String patchUrl, int targetVersion) {
        File dlDir = GameStorage.getDownloadDirectory(this);
        String zipName = "patch_v" + targetVersion + ".zip";
        File zipFile = new File(dlDir, zipName);
        if (zipFile.exists()) {
            zipFile.delete();
        }

        mDownloadingStatus = true;
        final long[] lastUpdate = {0L};
        final boolean[] downloadOk = {false};

        PRDownloader.download(patchUrl, dlDir.getAbsolutePath(), zipName)
                .build()
                .setOnProgressListener(progress -> {
                    if (System.currentTimeMillis() - lastUpdate[0] > 100) {
                        lastUpdate[0] = System.currentTimeMillis();
                        if (mActivityMessenger != null) {
                            Message obtain = Message.obtain(mInHandler, 4);
                            obtain.getData().putString("status", UpdateActivity.UpdateStatus.DownloadGameData.name());
                            obtain.getData().putBoolean("withProgress", true);
                            obtain.getData().putLong("current", progress.currentBytes);
                            obtain.getData().putLong("total", Math.max(1L, progress.totalBytes));
                            obtain.getData().putString("filename", zipName);
                            obtain.getData().putLong("totalfiles", 1);
                            obtain.getData().putLong("currentfile", 1);
                            try {
                                mActivityMessenger.send(obtain);
                            } catch (RemoteException e) {
                                e.printStackTrace();
                            }
                        }
                    }
                })
                .start(new OnDownloadListener() {
                    @Override
                    public void onDownloadComplete() {
                        downloadOk[0] = true;
                        mDownloadingStatus = false;
                    }

                    @Override
                    public void onError(Error error) {
                        downloadOk[0] = false;
                        mDownloadingStatus = false;
                    }
                });

        while (mDownloadingStatus) {
            try {
                Thread.sleep(30);
            } catch (InterruptedException e) {
                e.printStackTrace();
            }
        }

        if (!downloadOk[0] || !zipFile.exists()) {
            handleUnavailableUpdateConfig("patch zip download failed");
            return;
        }

        // Extract patch zip into game directory
        boolean extracted = extractPatchZip(zipFile);
        if (zipFile.exists()) {
            zipFile.delete();
        }

        if (!extracted) {
            handleUnavailableUpdateConfig(mLastError.isEmpty() ? "patch zip extract failed" : mLastError);
            return;
        }

        getSharedPreferences(PREFS_NAME, MODE_PRIVATE)
                .edit()
                .putInt(KEY_LOCAL_PATCH_VERSION, targetVersion)
                .apply();

        notifyModUpdateFinished();
    }

    private boolean extractPatchZip(File zipFile) {
        String basePath = GameStorage.getGameBasePath(this);
        File baseDir = new File(basePath);
        if (!baseDir.exists()) {
            baseDir.mkdirs();
        }

        try {
            String canonicalBase = baseDir.getCanonicalPath();
            long totalSize = Math.max(1L, zipFile.length());
            long processed = 0L;

            try (ZipInputStream zis = new ZipInputStream(new BufferedInputStream(new FileInputStream(zipFile)))) {
                ZipEntry entry;
                byte[] buffer = new byte[16384];
                while ((entry = zis.getNextEntry()) != null) {
                    String name = entry.getName().replace("\\", "/");
                    // Strip leading wrapper folder if zipped with parent folder
                    if (name.startsWith("4kingoflegend/")) {
                        name = name.substring(14);
                    } else if (name.startsWith("GTA/")) {
                        name = name.substring(4);
                    } else if (name.startsWith("gta/")) {
                        name = name.substring(4);
                    } else if (name.startsWith("files/")) {
                        name = name.substring(6);
                    }

                    if (name.isEmpty()) {
                        zis.closeEntry();
                        continue;
                    }

                    File outFile = new File(baseDir, name);
                    if (!outFile.getCanonicalPath().startsWith(canonicalBase + File.separator)
                            && !outFile.getCanonicalPath().equals(canonicalBase)) {
                        zis.closeEntry();
                        continue;
                    }

                    if (entry.isDirectory() || name.endsWith("/")) {
                        outFile.mkdirs();
                    } else {
                        File parent = outFile.getParentFile();
                        if (parent != null && !parent.exists()) {
                            parent.mkdirs();
                        }
                        if (outFile.exists()) {
                            outFile.delete();
                        }
                        try (BufferedOutputStream bos = new BufferedOutputStream(new FileOutputStream(outFile))) {
                            int len;
                            while ((len = zis.read(buffer)) != -1) {
                                bos.write(buffer, 0, len);
                            }
                        }
                        if (entry.getCompressedSize() > 0) {
                            processed += entry.getCompressedSize();
                        }
                        sendUnpackProgress(outFile.getName(), Math.min(processed, totalSize), totalSize);
                    }
                    zis.closeEntry();
                }
            }
            return true;
        } catch (Exception e) {
            Log.e("UpdateService", "Failed to extract patch zip", e);
            mLastError = "แตกไฟล์พลาด: " + e.getClass().getSimpleName() + " (" + e.getMessage() + ")";
            return false;
        }
    }

    private void sendUnpackProgress(String filename, long current, long total) {
        if (mActivityMessenger == null) return;
        Message obtain = Message.obtain(mInHandler, 4);
        obtain.getData().putString("status", UpdateActivity.UpdateStatus.CheckUpdate.name());
        obtain.getData().putBoolean("withProgress", true);
        obtain.getData().putBoolean("unpacking", true);
        obtain.getData().putString("filename", "กำลังติดตั้งไฟล์: " + filename);
        obtain.getData().putLong("current", current);
        obtain.getData().putLong("total", Math.max(1L, total));
        obtain.replyTo = mMessenger;
        try {
            mActivityMessenger.send(obtain);
        } catch (RemoteException ignored) {
        }
    }

    public void updateGame() {
        if (!isHttpUrl(mUpdateGameURL)) {
            HttpURLConnection conn = null;
            BufferedReader reader = null;
            try {
                URL url = new URL(PATCH_JSON_URL);
                conn = (HttpURLConnection) url.openConnection();
                conn.setConnectTimeout(10000);
                conn.setReadTimeout(10000);
                conn.connect();
                reader = new BufferedReader(new InputStreamReader(conn.getInputStream()));
                StringBuilder sb = new StringBuilder();
                String line;
                while ((line = reader.readLine()) != null) {
                    sb.append(line);
                }
                JSONObject cfg = new JSONObject(sb.toString());
                mUpdateVersion = cfg.optInt("apk_version_code", mUpdateVersion);
                mUpdateGameURL = cfg.optString("apk_url", "");
            } catch (Exception e) {
                Log.w("UpdateService", "Failed to fetch patch.json for APK update", e);
            } finally {
                try { if (reader != null) reader.close(); } catch (IOException ignored) {}
                if (conn != null) conn.disconnect();
            }
        }
        if (isGameUpdateExists() && isHttpUrl(mUpdateGameURL)) {
            downloadGame();
            return;
        }
        handleUnavailableUpdateConfig("apk_url");
    }

    public void downloadGame() {
        if (!isHttpUrl(mUpdateGameURL)) {
            handleUnavailableUpdateConfig("apk_url");
            return;
        }

        mDownloadingStatus = true;
        File file = new File(GameStorage.getDownloadDirectory(this), "update.apk");
        if (file.exists()) {
            file.delete();
        }

        final long[] lastUpdate = {0L};
        PRDownloader.download(mUpdateGameURL, GameStorage.getDownloadDirectory(this).getAbsolutePath(), "update.apk")
                .build()
                .setOnProgressListener(progress -> {
                    if (System.currentTimeMillis() - lastUpdate[0] > 100) {
                        lastUpdate[0] = System.currentTimeMillis();
                        if (mActivityMessenger != null) {
                            Message obtain = Message.obtain(mInHandler, 4);
                            obtain.getData().putString("status", UpdateActivity.UpdateStatus.DownloadGame.name());
                            obtain.getData().putBoolean("withProgress", true);
                            obtain.getData().putLong("current", progress.currentBytes);
                            obtain.getData().putLong("total", Math.max(1L, progress.totalBytes));
                            obtain.getData().putString("filename", "4kings_update.apk");
                            obtain.getData().putLong("totalfiles", 1);
                            obtain.getData().putLong("currentfile", 1);
                            try {
                                mActivityMessenger.send(obtain);
                            } catch (RemoteException e) {
                                e.printStackTrace();
                            }
                        }
                    }
                })
                .start(new OnDownloadListener() {
                    @Override
                    public void onDownloadComplete() {
                        mDownloadingStatus = false;
                        if (mActivityMessenger != null) {
                            Message obtain = Message.obtain(mInHandler, 2);
                            obtain.getData().putBoolean("status", true);
                            obtain.getData().putString("apkPath", file.getAbsolutePath());
                            obtain.replyTo = mMessenger;
                            try {
                                mActivityMessenger.send(obtain);
                            } catch (RemoteException e) {
                                e.printStackTrace();
                            }
                        }
                    }

                    @Override
                    public void onError(Error error) {
                        mDownloadingStatus = false;
                        handleUnavailableUpdateConfig("apk download failed");
                    }
                });

        while (mDownloadingStatus) {
            try {
                Thread.sleep(30);
            } catch (InterruptedException e) {
                e.printStackTrace();
            }
        }
    }

    public void setUpdateStatus(UpdateActivity.UpdateStatus updateStatus) {
        if (updateStatus.name().length() != 0 && mUpdateStatus != updateStatus) {
            mUpdateStatus = updateStatus;
            sendStatusMessage(4, "status", mUpdateStatus.name());
        }
    }

    private boolean isHttpUrl(String value) {
        if (TextUtils.isEmpty(value)) {
            return false;
        }
        Uri uri = Uri.parse(value.trim());
        String scheme = uri.getScheme();
        return ("http".equalsIgnoreCase(scheme) || "https".equalsIgnoreCase(scheme))
                && !TextUtils.isEmpty(uri.getHost());
    }

    private void handleUnavailableUpdateConfig(String key) {
        Log.w("UpdateService", "Update unavailable: " + key);
        mDownloadingStatus = false;
        mGameStatus = UpdateActivity.GameStatus.Unknown;
        setUpdateStatus(UpdateActivity.UpdateStatus.Undefined);
        if (mActivityMessenger != null) {
            Message obtain = Message.obtain(mInHandler, 5);
            obtain.getData().putString("status", mGameStatus.name());
            obtain.getData().putString("reason", key);
            obtain.replyTo = mMessenger;
            try {
                mActivityMessenger.send(obtain);
            } catch (RemoteException e) {
                e.printStackTrace();
            }
        }
    }

    public boolean isGameUpdateExists() {
        try {
            PackageInfo packageInfo = getPackageManager().getPackageInfo(getPackageName(), PackageManager.GET_ACTIVITIES);
            return mUpdateVersion > packageInfo.versionCode;
        } catch (PackageManager.NameNotFoundException e) {
            e.printStackTrace();
            return false;
        }
    }
}
