package com.kurdish.roleplay.game.ui;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.InputMethodManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebChromeClient;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;

import com.kurdish.roleplay.game.SAMP;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public class CefOverlayManager {
    private static final String TAG = "CefOverlay";
    private static final String BASE_URL = "http://154.197.69.97/cef/";
    private static final String CEF_SHIM_JS =
            "if(typeof window.cef==='undefined'){"
            + "window.cef={events:{},"
            + "on:function(e,cb){this.events[e]=cb;},"
            + "_trigger:function(e,a){if(this.events[e])this.events[e].apply(null,a);},"
            + "emit:function(e){var a=Array.prototype.slice.call(arguments,1);"
            + "if(window.androidCef&&window.androidCef.emitEvent)window.androidCef.emitEvent(e,JSON.stringify(a));},"
            + "set_focus:function(s){if(window.androidCef&&window.androidCef.setFocus)window.androidCef.setFocus(!!s);}"
            + "};}";

    private final SAMP mActivity;
    private final FrameLayout mContainer;
    private final Handler mMainHandler = new Handler(Looper.getMainLooper());

    private static class OverlayWebView extends WebView {
        boolean allowTouch = false;

        OverlayWebView(Context context) {
            super(context);
        }

        @Override
        public boolean dispatchTouchEvent(MotionEvent ev) {
            return allowTouch && super.dispatchTouchEvent(ev);
        }

        @SuppressLint("ClickableViewAccessibility")
        @Override
        public boolean onTouchEvent(MotionEvent event) {
            return allowTouch && super.onTouchEvent(event);
        }
    }

    private static class BrowserEntry {
        int id;
        OverlayWebView webView;
        boolean loaded = false;
        boolean focused = false;
        boolean hidden = false;
        final List<String> pendingScripts = new ArrayList<>();
    }

    private static class ChunkBuffer {
        int total;
        String[] parts;
        int received = 0;
    }

    private final Map<Integer, BrowserEntry> mBrowsers = new HashMap<>();
    private final Map<Integer, ChunkBuffer> mChunkBuffers = new HashMap<>();

    public CefOverlayManager(SAMP activity) {
        mActivity = activity;
        mContainer = new FrameLayout(activity);
        mContainer.setBackgroundColor(Color.TRANSPARENT);
        mActivity.addContentView(mContainer, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
        ));
    }

    public void handleServerMessage(final String rawMsg) {
        if (rawMsg == null || !rawMsg.startsWith("$cef:")) return;

        mMainHandler.post(() -> {
            try {
                if (rawMsg.startsWith("$cef:open ")) {
                    handleOpen(rawMsg.substring(10));
                } else if (rawMsg.startsWith("$cef:close ")) {
                    handleClose(rawMsg.substring(11));
                } else if (rawMsg.startsWith("$cef:show ")) {
                    handleShow(rawMsg.substring(10));
                } else if (rawMsg.startsWith("$cef:hide ")) {
                    handleHide(rawMsg.substring(10));
                } else if (rawMsg.startsWith("$cef:focus ")) {
                    handleFocus(rawMsg.substring(11));
                } else if (rawMsg.startsWith("$cef:emit ")) {
                    handleEmit(rawMsg.substring(10));
                }
            } catch (Exception e) {
                Log.e(TAG, "Error handling CEF msg: " + rawMsg, e);
            }
        });
    }

    private void handleOpen(String payload) {
        String[] parts = payload.split("\\|", -1);
        if (parts.length < 2) return;

        int browserId = parseIntSafe(parts[0].trim(), -1);
        if (browserId < 0) return;

        String urlPart = parts[1].trim();
        boolean hidden = parts.length >= 3 && "1".equals(parts[2].trim());
        boolean focused = parts.length >= 4 && "1".equals(parts[3].trim());

        String fullUrl;
        if (urlPart.startsWith("http://") || urlPart.startsWith("https://")) {
            fullUrl = urlPart;
        } else {
            while (urlPart.startsWith("/")) urlPart = urlPart.substring(1);
            fullUrl = BASE_URL + urlPart;
        }

        BrowserEntry entry = mBrowsers.get(browserId);
        if (entry == null) {
            entry = createBrowserEntry(browserId);
            mBrowsers.put(browserId, entry);
        }

        entry.hidden = hidden;
        entry.focused = focused;
        entry.loaded = false;
        entry.pendingScripts.clear();
        applyBrowserState(entry);

        Log.i(TAG, "Open browser " + browserId + " -> " + fullUrl + " hidden=" + hidden + " focused=" + focused);
        entry.webView.loadUrl(fullUrl);
    }

    private void handleClose(String payload) {
        int browserId = parseIntSafe(payload.trim(), -1);
        BrowserEntry entry = mBrowsers.remove(browserId);
        if (entry != null && entry.webView != null) {
            if (entry.focused) {
                hideKeyboard(entry.webView);
                entry.webView.clearFocus();
            }
            mContainer.removeView(entry.webView);
            entry.webView.destroy();
        }
    }

    private void handleShow(String payload) {
        String[] parts = payload.split("\\|", -1);
        int browserId = parseIntSafe(parts[0].trim(), -1);
        BrowserEntry entry = mBrowsers.get(browserId);
        if (entry == null) return;
        entry.hidden = false;
        if (parts.length >= 2) {
            entry.focused = "1".equals(parts[1].trim());
        }
        applyBrowserState(entry);
    }

    private void handleHide(String payload) {
        int browserId = parseIntSafe(payload.trim(), -1);
        BrowserEntry entry = mBrowsers.get(browserId);
        if (entry == null) return;
        entry.hidden = true;
        entry.focused = false;
        applyBrowserState(entry);
    }

    private void handleFocus(String payload) {
        String[] parts = payload.split("\\|", -1);
        if (parts.length < 2) return;
        int browserId = parseIntSafe(parts[0].trim(), -1);
        BrowserEntry entry = mBrowsers.get(browserId);
        if (entry == null) return;
        entry.focused = "1".equals(parts[1].trim());
        applyBrowserState(entry);
    }

    private void handleEmit(String payload) {
        if (payload.startsWith("~|")) {
            // Chunked format: ~|<msgId>|<idx>|<totalChunks>|<chunk>
            String[] parts = payload.split("\\|", 5);
            if (parts.length < 5) return;
            int msgId = parseIntSafe(parts[1], -1);
            int idx = parseIntSafe(parts[2], -1);
            int total = parseIntSafe(parts[3], 0);
            String chunk = parts[4];
            if (msgId < 0 || idx < 0 || total <= 0 || idx >= total) return;

            ChunkBuffer cb = mChunkBuffers.get(msgId);
            if (cb == null || cb.total != total) {
                cb = new ChunkBuffer();
                cb.total = total;
                cb.parts = new String[total];
                mChunkBuffers.put(msgId, cb);
            }
            if (cb.parts[idx] == null) {
                cb.parts[idx] = chunk;
                cb.received++;
            }
            if (cb.received >= cb.total) {
                StringBuilder sb = new StringBuilder();
                for (int i = 0; i < cb.total; i++) {
                    if (cb.parts[i] != null) sb.append(cb.parts[i]);
                }
                mChunkBuffers.remove(msgId);
                dispatchEmit(sb.toString());
            }
            return;
        }

        dispatchEmit(payload);
    }

    private void dispatchEmit(String eventPayload) {
        int sep = eventPayload.indexOf('|');
        if (sep <= 0) return;

        String eventName = eventPayload.substring(0, sep);
        String jsonArgs = eventPayload.substring(sep + 1);
        if (jsonArgs.isEmpty()) jsonArgs = "[]";

        String js = "if(window.cef&&window.cef._trigger){window.cef._trigger("
                + jsQuote(eventName) + "," + jsonArgs + ");}";

        for (BrowserEntry entry : mBrowsers.values()) {
            if (entry.webView == null) continue;
            if (entry.loaded) {
                entry.webView.evaluateJavascript(js, null);
            } else {
                if (entry.pendingScripts.size() < 32) {
                    entry.pendingScripts.add(js);
                }
            }
        }
    }

    @SuppressLint({"SetJavaScriptEnabled", "ClickableViewAccessibility"})
    private BrowserEntry createBrowserEntry(final int browserId) {
        final BrowserEntry entry = new BrowserEntry();
        entry.id = browserId;

        OverlayWebView wv = new OverlayWebView(mActivity);
        wv.setBackgroundColor(Color.TRANSPARENT);
        wv.setLayerType(View.LAYER_TYPE_HARDWARE, null);

        WebSettings ws = wv.getSettings();
        ws.setJavaScriptEnabled(true);
        ws.setDomStorageEnabled(true);
        ws.setAllowFileAccess(true);
        ws.setMediaPlaybackRequiresUserGesture(false);
        ws.setMixedContentMode(WebSettings.MIXED_CONTENT_ALWAYS_ALLOW);
        ws.setCacheMode(WebSettings.LOAD_DEFAULT);

        wv.addJavascriptInterface(new AndroidCefBridge(browserId), "androidCef");
        wv.setWebChromeClient(new WebChromeClient());
        wv.setWebViewClient(new WebViewClient() {
            @Override
            public void onPageStarted(WebView view, String url, Bitmap favicon) {
                super.onPageStarted(view, url, favicon);
                view.evaluateJavascript(CEF_SHIM_JS, null);
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                super.onPageFinished(view, url);
                view.evaluateJavascript(CEF_SHIM_JS
                        + "if(!window.__cefReadySent){window.__cefReadySent=true;window.dispatchEvent(new Event('cefReady'));}", null);

                entry.loaded = true;
                for (String js : entry.pendingScripts) {
                    view.evaluateJavascript(js, null);
                }
                entry.pendingScripts.clear();
            }
        });

        entry.webView = wv;
        mContainer.addView(wv, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
        ));
        return entry;
    }

    @SuppressLint("ClickableViewAccessibility")
    private void applyBrowserState(final BrowserEntry entry) {
        if (entry == null || entry.webView == null) return;
        final boolean canTouch = (entry.focused && !entry.hidden);
        entry.webView.allowTouch = canTouch;
        entry.webView.setVisibility(entry.hidden ? View.GONE : View.VISIBLE);
        if (canTouch) {
            entry.webView.bringToFront();
            entry.webView.setFocusable(true);
            entry.webView.setFocusableInTouchMode(true);
            entry.webView.setClickable(true);
            entry.webView.setOnTouchListener(null);
            entry.webView.requestFocus();
        } else {
            hideKeyboard(entry.webView);
            entry.webView.clearFocus();
            entry.webView.setFocusable(false);
            entry.webView.setFocusableInTouchMode(false);
            entry.webView.setClickable(false);
            entry.webView.setOnTouchListener((v, event) -> false);
        }
    }

    private void hideKeyboard(View view) {
        try {
            InputMethodManager imm = (InputMethodManager) mActivity.getSystemService(Context.INPUT_METHOD_SERVICE);
            if (imm != null && view != null) {
                imm.hideSoftInputFromWindow(view.getWindowToken(), 0);
            }
        } catch (Exception ignored) {
        }
    }

    public void destroyAll() {
        mMainHandler.post(() -> {
            for (BrowserEntry entry : mBrowsers.values()) {
                if (entry.webView != null) {
                    mContainer.removeView(entry.webView);
                    entry.webView.destroy();
                }
            }
            mBrowsers.clear();
            mChunkBuffers.clear();
        });
    }

    private class AndroidCefBridge {
        private final int mBrowserId;

        AndroidCefBridge(int browserId) {
            mBrowserId = browserId;
        }

        @JavascriptInterface
        public void emitEvent(final String eventName, final String jsonArgs) {
            if (eventName == null || eventName.isEmpty()) return;
            final String args = (jsonArgs == null || jsonArgs.isEmpty()) ? "[]" : jsonArgs;
            if ("auth:request_init".equals(eventName)) {
                mActivity.sendCefCommand("/cefreqinit");
            } else {
                mActivity.sendCefCommand("/cefcall " + eventName + " " + args);
            }
        }

        @JavascriptInterface
        public void setFocus(final boolean focus) {
            mMainHandler.post(() -> {
                BrowserEntry entry = mBrowsers.get(mBrowserId);
                if (entry != null) {
                    entry.focused = focus;
                    applyBrowserState(entry);
                }
            });
        }
    }

    private static int parseIntSafe(String s, int def) {
        try {
            return Integer.parseInt(s);
        } catch (Exception e) {
            return def;
        }
    }

    private static String jsQuote(String s) {
        if (s == null) return "\"\"";
        return "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"") + "\"";
    }
}

