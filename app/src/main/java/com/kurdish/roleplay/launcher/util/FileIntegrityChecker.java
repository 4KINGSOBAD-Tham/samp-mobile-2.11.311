package com.kurdish.roleplay.launcher.util;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStreamReader;
import java.io.RandomAccessFile;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Locale;
import java.util.Set;

public final class FileIntegrityChecker {
    private static final String HASH_MANIFEST_URL = "http://154.197.69.97/cef/file_hashes.json";
    private static final long SAMPLE_CHUNK_BYTES = 1024L * 1024L; // 1 MB head + mid + tail
    private static final int MAX_REPORTED_ISSUES = 10;

    public interface Callback {
        void onProgress(int checked, int total, String currentFile);
        void onResult(boolean passed, String message, List<String> issues);
    }

    private FileIntegrityChecker() {
    }

    public static void verifyAsync(final Context context, final Callback callback) {
        final Handler mainHandler = new Handler(Looper.getMainLooper());
        new Thread(() -> {
            final List<String> issues = new ArrayList<>();
            try {
                String jsonText = fetchManifest(HASH_MANIFEST_URL);
                if (jsonText == null) {
                    // Manifest not uploaded yet -> allow launch without blocking
                    postResult(mainHandler, callback, true, "ไม่พบไฟล์รายการตรวจสอบ (ข้ามชั่วคราว)", issues);
                    return;
                }

                JSONObject root = new JSONObject(jsonText);
                if (!root.optBoolean("enabled", true)) {
                    postResult(mainHandler, callback, true, "ปิดการตรวจสอบไฟล์ชั่วคราว", issues);
                    return;
                }

                JSONObject filesObj = root.optJSONObject("files");
                if (filesObj == null || filesObj.length() == 0) {
                    postResult(mainHandler, callback, true, "ยังไม่มีรายการไฟล์ตรวจสอบ", issues);
                    return;
                }

                Set<String> expectedLowerPaths = new HashSet<>();
                List<String> ignorePrefixes = toLowerList(root.optJSONArray("ignorePrefixes"));
                List<String> ignoreExact = toLowerList(root.optJSONArray("ignoreFiles"));
                List<String> bannedExts = toLowerList(root.optJSONArray("bannedExtensions"));
                if (bannedExts.isEmpty()) {
                    bannedExts.add(".csa");
                    bannedExts.add(".csi");
                    bannedExts.add(".asi");
                    bannedExts.add(".lua");
                    bannedExts.add(".luac");
                    bannedExts.add(".cleo");
                }

                File baseDir = GameStorage.getGameBaseDirectory(context);
                int total = filesObj.length();
                int index = 0;

                Iterator<String> keys = filesObj.keys();
                while (keys.hasNext()) {
                    String relPath = keys.next();
                    String normPath = relPath.replace('\\', '/');
                    expectedLowerPaths.add(normPath.toLowerCase(Locale.ROOT));

                    index++;
                    if (index == 1 || index % 10 == 0 || index == total) {
                        postProgress(mainHandler, callback, index, total, normPath);
                    }

                    JSONObject meta = filesObj.optJSONObject(relPath);
                    if (meta == null) continue;

                    long expectedSize = meta.optLong("size", -1L);
                    String expectedHash = meta.optString("sha256", "");
                    String mode = meta.optString("mode", "full");

                    File target = new File(baseDir, normPath);
                    if (!target.exists() || !target.isFile()) {
                        addIssue(issues, "[ไฟล์หาย] " + normPath);
                        continue;
                    }

                    if (expectedSize >= 0 && target.length() != expectedSize) {
                        addIssue(issues, "[ขนาดไม่ตรง] " + normPath);
                        continue;
                    }

                    if (!expectedHash.isEmpty()) {
                        String actualHash = "sample".equalsIgnoreCase(mode)
                                ? computeSampleSha256(target)
                                : computeFullSha256(target);
                        if (actualHash == null || !actualHash.equalsIgnoreCase(expectedHash)) {
                            addIssue(issues, "[ไฟล์ถูกแก้ไข] " + normPath);
                        }
                    }
                }

                if (root.optBoolean("checkExtraFiles", true)) {
                    scanExtraFiles(baseDir, "", expectedLowerPaths, ignorePrefixes, ignoreExact, bannedExts, issues);
                }

                if (issues.isEmpty()) {
                    postResult(mainHandler, callback, true, "ตรวจสอบไฟล์เกมผ่านทั้งหมด (" + total + " ไฟล์)", issues);
                } else {
                    postResult(mainHandler, callback, false, "ตรวจพบไฟล์เกมไม่ตรงกับต้นฉบับ", issues);
                }
            } catch (Exception e) {
                addIssue(issues, "เกิดข้อผิดพลาดในการตรวจสอบ: " + e.getMessage());
                postResult(mainHandler, callback, false, "ไม่สามารถตรวจสอบไฟล์เกมได้", issues);
            }
        }, "FileIntegrityThread").start();
    }

    private static void scanExtraFiles(
            File dir,
            String prefix,
            Set<String> expectedLowerPaths,
            List<String> ignorePrefixes,
            List<String> ignoreExact,
            List<String> bannedExts,
            List<String> issues
    ) {
        if (issues.size() >= MAX_REPORTED_ISSUES || dir == null || !dir.isDirectory()) return;
        File[] children = dir.listFiles();
        if (children == null) return;

        for (File child : children) {
            if (issues.size() >= MAX_REPORTED_ISSUES) return;
            String rel = prefix.isEmpty() ? child.getName() : (prefix + "/" + child.getName());
            String lower = rel.toLowerCase(Locale.ROOT);

            if (isIgnored(lower, ignorePrefixes, ignoreExact)) continue;

            if (child.isDirectory()) {
                if (lower.equals("cleo") || lower.equals("monetloader") || lower.equals("modloader")) {
                    addIssue(issues, "[โฟลเดอร์ต้องห้าม] " + rel);
                    continue;
                }
                scanExtraFiles(child, rel, expectedLowerPaths, ignorePrefixes, ignoreExact, bannedExts, issues);
            } else if (child.isFile()) {
                for (String ext : bannedExts) {
                    if (lower.endsWith(ext)) {
                        addIssue(issues, "[ไฟล์ต้องห้าม] " + rel);
                        return;
                    }
                }
                if (!expectedLowerPaths.contains(lower)) {
                    addIssue(issues, "[ไฟล์แปลกปลอม] " + rel);
                }
            }
        }
    }

    private static boolean isIgnored(String lowerPath, List<String> ignorePrefixes, List<String> ignoreExact) {
        for (String exact : ignoreExact) {
            if (lowerPath.equals(exact)) return true;
        }
        for (String pfx : ignorePrefixes) {
            if (lowerPath.startsWith(pfx)) return true;
        }
        return false;
    }

    private static void addIssue(List<String> issues, String msg) {
        if (issues.size() < MAX_REPORTED_ISSUES) {
            issues.add(msg);
        }
    }

    private static List<String> toLowerList(JSONArray arr) {
        List<String> out = new ArrayList<>();
        if (arr == null) return out;
        for (int i = 0; i < arr.length(); i++) {
            String s = arr.optString(i, "").trim().replace('\\', '/').toLowerCase(Locale.ROOT);
            if (!s.isEmpty()) out.add(s);
        }
        return out;
    }

    private static String fetchManifest(String urlStr) {
        HttpURLConnection conn = null;
        try {
            URL url = new URL(urlStr + "?t=" + System.currentTimeMillis());
            conn = (HttpURLConnection) url.openConnection();
            conn.setConnectTimeout(6000);
            conn.setReadTimeout(8000);
            conn.setUseCaches(false);
            int code = conn.getResponseCode();
            if (code == HttpURLConnection.HTTP_NOT_FOUND) {
                return null;
            }
            if (code != HttpURLConnection.HTTP_OK) {
                throw new RuntimeException("HTTP " + code);
            }
            try (BufferedReader reader = new BufferedReader(
                    new InputStreamReader(conn.getInputStream(), StandardCharsets.UTF_8))) {
                StringBuilder sb = new StringBuilder();
                String line;
                while ((line = reader.readLine()) != null) {
                    sb.append(line).append('\n');
                }
                return sb.toString();
            }
        } catch (Exception e) {
            return null;
        } finally {
            if (conn != null) conn.disconnect();
        }
    }

    private static String computeFullSha256(File file) {
        try (FileInputStream fis = new FileInputStream(file)) {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] buf = new byte[65536];
            int read;
            while ((read = fis.read(buf)) != -1) {
                md.update(buf, 0, read);
            }
            return toHex(md.digest());
        } catch (Exception e) {
            return null;
        }
    }

    private static String computeSampleSha256(File file) {
        long len = file.length();
        if (len <= SAMPLE_CHUNK_BYTES * 3L) {
            return computeFullSha256(file);
        }
        try (RandomAccessFile raf = new RandomAccessFile(file, "r")) {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            long[] offsets = new long[]{
                    0L,
                    Math.max(0L, (len / 2L) - (SAMPLE_CHUNK_BYTES / 2L)),
                    Math.max(0L, len - SAMPLE_CHUNK_BYTES)
            };
            byte[] buf = new byte[65536];
            for (long offset : offsets) {
                raf.seek(offset);
                long remaining = SAMPLE_CHUNK_BYTES;
                while (remaining > 0) {
                    int toRead = (int) Math.min(buf.length, remaining);
                    int n = raf.read(buf, 0, toRead);
                    if (n <= 0) break;
                    md.update(buf, 0, n);
                    remaining -= n;
                }
            }
            return toHex(md.digest());
        } catch (Exception e) {
            return null;
        }
    }

    private static String toHex(byte[] bytes) {
        StringBuilder sb = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) {
            sb.append(String.format("%02x", b));
        }
        return sb.toString();
    }

    private static void postProgress(Handler h, Callback cb, int checked, int total, String file) {
        h.post(() -> cb.onProgress(checked, total, file));
    }

    private static void postResult(Handler h, Callback cb, boolean passed, String msg, List<String> issues) {
        h.post(() -> cb.onResult(passed, msg, issues));
    }

    public static void generateManifestAsync(final Context context, final Callback callback) {
        final Handler mainHandler = new Handler(Looper.getMainLooper());
        new Thread(() -> {
            final List<String> issues = new ArrayList<>();
            try {
                File baseDir = GameStorage.getGameBaseDirectory(context);
                List<File> collected = new ArrayList<>();
                collectGameFiles(baseDir, "", collected);

                JSONObject filesObj = new JSONObject();
                int total = collected.size();
                for (int i = 0; i < total; i++) {
                    File f = collected.get(i);
                    String rel = f.getAbsolutePath().substring(baseDir.getAbsolutePath().length() + 1)
                            .replace('\\', '/');
                    if (i == 0 || (i + 1) % 10 == 0 || i + 1 == total) {
                        postProgress(mainHandler, callback, i + 1, total, rel);
                    }
                    boolean useSample = f.length() > SAMPLE_CHUNK_BYTES * 3L;
                    String hash = useSample ? computeSampleSha256(f) : computeFullSha256(f);
                    if (hash == null) continue;

                    JSONObject meta = new JSONObject();
                    meta.put("size", f.length());
                    meta.put("sha256", hash);
                    meta.put("mode", useSample ? "sample" : "full");
                    filesObj.put(rel, meta);
                }

                JSONObject root = new JSONObject();
                root.put("enabled", true);
                root.put("checkExtraFiles", true);

                JSONArray ignorePrefixes = new JSONArray();
                ignorePrefixes.put("samp/");
                ignorePrefixes.put("download/");
                root.put("ignorePrefixes", ignorePrefixes);

                JSONArray ignoreFiles = new JSONArray();
                for (String ig : new String[]{"samp_log.txt", "svlog.txt", "gta_sa.set", "gtasatelem.set", "settings.ini", "scache.txt", "scache_small.txt", "scache_small_low.txt"}) {
                    ignoreFiles.put(ig);
                }
                root.put("ignoreFiles", ignoreFiles);

                JSONArray banned = new JSONArray();
                for (String ext : new String[]{".csa", ".csi", ".asi", ".lua", ".luac", ".cleo"}) {
                    banned.put(ext);
                }
                root.put("bannedExtensions", banned);
                root.put("files", filesObj);

                File outDir = new File("/storage/emulated/0/Download");
                if (!outDir.exists()) outDir.mkdirs();
                File outFile = new File(outDir, "file_hashes.json");
                try (java.io.FileOutputStream fos = new java.io.FileOutputStream(outFile)) {
                    fos.write(root.toString(2).getBytes(StandardCharsets.UTF_8));
                } catch (Exception writeErr) {
                    outFile = new File(context.getExternalFilesDir(null), "file_hashes.json");
                    try (java.io.FileOutputStream fos = new java.io.FileOutputStream(outFile)) {
                        fos.write(root.toString(2).getBytes(StandardCharsets.UTF_8));
                    }
                }

                postResult(mainHandler, callback, true,
                        "สร้างไฟล์สำเร็จ (" + filesObj.length() + " ไฟล์)\n" + outFile.getAbsolutePath(),
                        issues);
            } catch (Exception e) {
                issues.add(e.getClass().getSimpleName() + ": " + e.getMessage());
                postResult(mainHandler, callback, false, "สร้างไม่สำเร็จ: " + e.getMessage(), issues);
            }
        }).start();
    }

    private static void collectGameFiles(File dir, String relPrefix, List<File> out) {
        File[] children = dir.listFiles();
        if (children == null) return;
        for (File child : children) {
            String rel = relPrefix.isEmpty() ? child.getName() : (relPrefix + "/" + child.getName());
            String lower = rel.toLowerCase(Locale.ROOT);
            if (child.isDirectory()) {
                if (lower.equals("download") || lower.equals("samp")) continue;
                collectGameFiles(child, rel, out);
            } else {
                String nameLower = child.getName().toLowerCase(Locale.ROOT);
                if (nameLower.equals("samp_log.txt") || nameLower.equals("svlog.txt")
                        || nameLower.equals("gta_sa.set") || nameLower.equals("gtasatelem.set")
                        || nameLower.equals("settings.ini") || nameLower.equals("gtasamp10.b")
                        || nameLower.equals(".htaccess") || nameLower.equals("scache.txt")
                        || nameLower.equals("scache_small.txt") || nameLower.equals("scache_small_low.txt")) {
                    continue;
                }
                out.add(child);
            }
        }
    }
}

