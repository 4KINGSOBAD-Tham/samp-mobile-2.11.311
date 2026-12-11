package com.kurdish.roleplay.launcher;

import android.content.Intent;
import android.content.pm.PackageInfo;
import android.os.Bundle;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.fragment.app.Fragment;

import com.kurdish.roleplay.R;
import com.kurdish.roleplay.game.SAMP;
import com.kurdish.roleplay.launcher.util.GameStorage;
import com.kurdish.roleplay.launcher.util.RemoteConfigManager;
import com.kurdish.roleplay.launcher.util.SampQueryAPI;

import org.ini4j.Wini;
import org.json.JSONArray;
import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.File;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;

public class HomeFragment extends Fragment {

    private static final String SERVER_IP = "154.197.69.97";
    private static final int SERVER_PORT = 7777;

    private TextView tvServerStatus;
    private EditText etPlayerNick;
    private View btnPlay;
    private ImageView ivPlayIcon;
    private TextView tvPlayText;
    private View btnUpdateApk;
    private TextView tvUpdateApkText;

    private volatile boolean apkUpdateAvailable = false;
    private volatile int remoteApkVersion = 0;
    private volatile int modUpdateCount = 0;

    @Nullable
    @Override
    public View onCreateView(@NonNull LayoutInflater inflater,
                             @Nullable ViewGroup container,
                             @Nullable Bundle savedInstanceState) {

        View view = inflater.inflate(R.layout.fragment_home, container, false);

        btnPlay = view.findViewById(R.id.btnPlay);
        ivPlayIcon = view.findViewById(R.id.ivPlayIcon);
        tvPlayText = view.findViewById(R.id.tvPlayText);
        btnUpdateApk = view.findViewById(R.id.btnUpdateApk);
        tvUpdateApkText = view.findViewById(R.id.tvUpdateApkText);

        View discordBtn = view.findViewById(R.id.discordBtn);
        View webBtn = view.findViewById(R.id.webBtn);
        View youtubeBtn = view.findViewById(R.id.youtubeBtn);
        tvServerStatus = view.findViewById(R.id.tvServerStatus);
        etPlayerNick = view.findViewById(R.id.etPlayerNick);

        loadNicknameFromIni();
        queryServerStatus();

        discordBtn.setOnClickListener(v -> openUrl(RemoteConfigManager.getString("discord")));
        webBtn.setOnClickListener(v -> openUrl(RemoteConfigManager.getString("website")));
        youtubeBtn.setOnClickListener(v -> openUrl(RemoteConfigManager.getString("youtube")));

        btnUpdateApk.setOnClickListener(v -> {
            if (apkUpdateAvailable) {
                launchUpdateActivity(UpdateActivity.UpdateMode.GameUpdate);
            } else {
                tvUpdateApkText.setText("กำลังเช็ค APK...");
                checkForUpdates(true);
            }
        });

        btnPlay.setOnClickListener(v -> {
            if (modUpdateCount > 0) {
                launchUpdateActivity(UpdateActivity.UpdateMode.GameDataUpdate);
                return;
            }

            String nick = etPlayerNick.getText() != null ? etPlayerNick.getText().toString().trim() : "";
            if (nick.isEmpty()) {
                Toast.makeText(requireContext(), "กรุณากรอกชื่อตัวละครก่อนเข้าเกม", Toast.LENGTH_SHORT).show();
                etPlayerNick.requestFocus();
                return;
            }
            saveNicknameToIni(nick);

            Intent intent = new Intent(requireActivity(), SAMP.class);
            intent.setFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
            startActivity(intent);
            requireActivity().overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
        });

        return view;
    }

    @Override
    public void onResume() {
        super.onResume();
        checkForUpdates(false);
    }

    private void launchUpdateActivity(UpdateActivity.UpdateMode mode) {
        if (!isAdded()) return;
        Intent intent = new Intent(requireActivity(), UpdateActivity.class);
        intent.putExtra("mode", mode.name());
        startActivity(intent);
        requireActivity().overridePendingTransition(R.anim.fade_in, R.anim.fade_out);
    }

    private void checkForUpdates(boolean userTriggeredApkCheck) {
        new Thread(() -> {
            boolean hasApkUpdate = false;
            int remoteVer = 0;
            int missingMods = 0;
            boolean fetched = false;

            try {
                String cfgJson = fetchHttpString(UpdateService.UPDATE_CONFIG_URL);
                if (cfgJson != null) {
                    JSONObject cfg = new JSONObject(cfgJson).getJSONObject("client_config");
                    remoteVer = cfg.optInt("version_code", 0);

                    PackageInfo pi = requireContext().getPackageManager()
                            .getPackageInfo(requireContext().getPackageName(), 0);
                    hasApkUpdate = remoteVer > pi.versionCode;

                    String filesUrl = cfg.optString("url_cache_files", "");
                    if (!filesUrl.isEmpty()) {
                        String filesJson = fetchHttpString(filesUrl);
                        if (filesJson != null) {
                            JSONArray arr = new JSONObject(filesJson).getJSONArray("files");
                            String base = GameStorage.getGameBasePath(requireContext());
                            for (int i = 0; i < arr.length(); i++) {
                                JSONObject obj = arr.getJSONObject(i);
                                String name = obj.optString("name", "");
                                long size = obj.optLong("size", 0);
                                String path = obj.optString("path", "");
                                if (path.isEmpty()) continue;
                                if ("samp_log.txt".equals(name) || "svlog.txt".equals(name)
                                        || "gtasatelem.set".equals(name) || "GTASAMP10.b".equals(name)
                                        || ".htaccess".equals(name) || "gta_sa.set".equals(name)
                                        || "settings.ini".equals(name)) {
                                    continue;
                                }
                                File local = new File(base + path);
                                if (!local.exists() || (size > 0 && local.length() != size)) {
                                    missingMods++;
                                }
                            }
                        }
                    }
                    fetched = true;
                }
            } catch (Exception ignored) {
            }

            if (!isAdded()) return;
            final boolean finalApkUpdate = hasApkUpdate;
            final int finalRemoteVer = remoteVer;
            final int finalMissingMods = missingMods;
            final boolean finalFetched = fetched;

            requireActivity().runOnUiThread(() -> {
                if (!isAdded()) return;
                apkUpdateAvailable = finalApkUpdate;
                remoteApkVersion = finalRemoteVer;
                modUpdateCount = finalMissingMods;

                if (finalApkUpdate) {
                    tvUpdateApkText.setText("อัพเดท APK (ใหม่!)");
                    tvUpdateApkText.setTextColor(0xFFFDE047);
                } else {
                    tvUpdateApkText.setText(finalFetched ? "APK ล่าสุดแล้ว" : "อัพเดท APK");
                    tvUpdateApkText.setTextColor(0xFFE2E8F0);
                }

                if (finalMissingMods > 0) {
                    btnPlay.setBackgroundResource(R.drawable.btn_4king_update_mod);
                    ivPlayIcon.setImageResource(android.R.drawable.stat_sys_download);
                    tvPlayText.setText("อัพเดท (" + finalMissingMods + ")");
                } else {
                    btnPlay.setBackgroundResource(R.drawable.btn_4king_play);
                    ivPlayIcon.setImageResource(R.drawable.ic_play_arrow);
                    tvPlayText.setText("เข้าเกม PLAY");
                }

                if (userTriggeredApkCheck) {
                    if (!finalFetched) {
                        Toast.makeText(requireContext(), "ไม่สามารถเชื่อมต่อเซิร์ฟเวอร์อัพเดทได้", Toast.LENGTH_SHORT).show();
                    } else if (finalApkUpdate) {
                        launchUpdateActivity(UpdateActivity.UpdateMode.GameUpdate);
                    } else {
                        Toast.makeText(requireContext(), "คุณใช้ APK เวอร์ชันล่าสุดแล้ว (v" + finalRemoteVer + ")", Toast.LENGTH_SHORT).show();
                    }
                }
            });
        }).start();
    }

    private String fetchHttpString(String urlStr) {
        HttpURLConnection conn = null;
        BufferedReader reader = null;
        try {
            URL url = new URL(urlStr);
            conn = (HttpURLConnection) url.openConnection();
            conn.setConnectTimeout(6000);
            conn.setReadTimeout(6000);
            conn.connect();
            if (conn.getResponseCode() != 200) return null;
            reader = new BufferedReader(new InputStreamReader(conn.getInputStream()));
            StringBuilder sb = new StringBuilder();
            String line;
            while ((line = reader.readLine()) != null) {
                sb.append(line);
            }
            return sb.toString();
        } catch (Exception e) {
            return null;
        } finally {
            try { if (reader != null) reader.close(); } catch (Exception ignored) {}
            if (conn != null) conn.disconnect();
        }
    }

    private void loadNicknameFromIni() {
        try {
            File f = GameStorage.getSettingsFile(requireContext());
            if (f.exists()) {
                Wini w = new Wini(f);
                String name = w.get("client", "name");
                if (name != null && !name.trim().isEmpty()) {
                    etPlayerNick.setText(name.trim());
                }
            }
        } catch (Exception ignored) {
        }
    }

    private void saveNicknameToIni(String nick) {
        try {
            File f = GameStorage.getSettingsFile(requireContext());
            if (f.exists()) {
                Wini w = new Wini(f);
                w.put("client", "name", nick);
                w.put("client", "host", SERVER_IP);
                w.put("client", "port", String.valueOf(SERVER_PORT));
                w.store();
            }
        } catch (Exception ignored) {
        }
    }

    private void queryServerStatus() {
        new Thread(() -> {
            try {
                SampQueryAPI query = new SampQueryAPI(SERVER_IP, SERVER_PORT);
                String[] info = query.mo7164b();
                if (!isAdded()) return;
                requireActivity().runOnUiThread(() -> {
                    if (info != null && info.length >= 4 && info[1] != null && info[2] != null) {
                        tvServerStatus.setText("● ออนไลน์ • ผู้เล่น " + info[1] + " / " + info[2] + " คน");
                        tvServerStatus.setTextColor(0xFF4ADE80);
                    } else {
                        tvServerStatus.setText("● เซิร์ฟเวอร์พร้อมเชื่อมต่อ (" + SERVER_IP + ")");
                        tvServerStatus.setTextColor(0xFFFDE047);
                    }
                });
            } catch (Exception e) {
                if (!isAdded()) return;
                requireActivity().runOnUiThread(() -> {
                    tvServerStatus.setText("● " + SERVER_IP + ":" + SERVER_PORT);
                    tvServerStatus.setTextColor(0xFFFDE047);
                });
            }
        }).start();
    }

    private void openUrl(String url) {
        if (url == null || !url.startsWith("http")) {
            Toast.makeText(requireContext(), "ยังไม่ได้ตั้งค่าลิงก์", Toast.LENGTH_SHORT).show();
            return;
        }
        Intent intent = new Intent(Intent.ACTION_VIEW, android.net.Uri.parse(url));
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        startActivity(intent);
    }
}
