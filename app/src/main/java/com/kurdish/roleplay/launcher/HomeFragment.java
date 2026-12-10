package com.kurdish.roleplay.launcher;

import android.app.AlertDialog;
import android.content.Intent;
import android.os.Bundle;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.fragment.app.Fragment;

import com.kurdish.roleplay.R;
import com.kurdish.roleplay.game.SAMP;
import com.kurdish.roleplay.launcher.util.FileIntegrityChecker;
import com.kurdish.roleplay.launcher.util.GameStorage;
import com.kurdish.roleplay.launcher.util.RemoteConfigManager;
import com.kurdish.roleplay.launcher.util.SampQueryAPI;

import org.ini4j.Wini;

import java.io.File;

public class HomeFragment extends Fragment {

    private static final String SERVER_IP = "154.197.69.97";
    private static final int SERVER_PORT = 7777;

    private TextView tvServerStatus;
    private EditText etPlayerNick;

    @Nullable
    @Override
    public View onCreateView(@NonNull LayoutInflater inflater,
                             @Nullable ViewGroup container,
                             @Nullable Bundle savedInstanceState) {

        View view = inflater.inflate(R.layout.fragment_home, container, false);

        View btnPlay = view.findViewById(R.id.btnPlay);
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

        btnPlay.setOnClickListener(v -> {
            String nick = etPlayerNick.getText() != null ? etPlayerNick.getText().toString().trim() : "";
            if (nick.isEmpty()) {
                Toast.makeText(requireContext(), "กรุณากรอกชื่อตัวละครก่อนเข้าเกม", Toast.LENGTH_SHORT).show();
                etPlayerNick.requestFocus();
                return;
            }
            saveNicknameToIni(nick);
            verifyAndLaunchGame();
        });

        return view;
    }

    private void verifyAndLaunchGame() {
        if (!isAdded()) return;
        final AlertDialog progressDialog = new AlertDialog.Builder(requireContext())
                .setTitle("กำลังตรวจสอบไฟล์เกม")
                .setMessage("กำลังเชื่อมต่อเซิร์ฟเวอร์ตรวจสอบ...")
                .setCancelable(false)
                .create();
        progressDialog.show();

        FileIntegrityChecker.verifyAsync(requireContext(), new FileIntegrityChecker.Callback() {
            @Override
            public void onProgress(int checked, int total, String currentFile) {
                if (!isAdded()) return;
                progressDialog.setMessage("กำลังตรวจสอบ (" + checked + "/" + total + ")\n" + currentFile);
            }

            @Override
            public void onResult(boolean passed, String message, java.util.List<String> issues) {
                if (progressDialog.isShowing()) {
                    progressDialog.dismiss();
                }
                if (!isAdded()) return;

                if (passed) {
                    Intent intent = new Intent(requireActivity(), SAMP.class);
                    intent.setFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
                    startActivity(intent);
                    requireActivity().overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
                } else {
                    StringBuilder sb = new StringBuilder(message).append("\n\n");
                    for (String issue : issues) {
                        sb.append("• ").append(issue).append("\n");
                    }
                    new AlertDialog.Builder(requireContext())
                            .setTitle("ไม่สามารถเข้าเกมได้")
                            .setMessage(sb.toString().trim())
                            .setPositiveButton("ตกลง", null)
                            .show();
                }
            }
        });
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
