package com.kurdish.roleplay.game.ui;

import android.app.Activity;
import android.content.Context;
import android.graphics.BlurMaskFilter;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.Animation;
import android.view.animation.AnimationUtils;
import android.widget.FrameLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.ImageView;

import androidx.constraintlayout.widget.ConstraintLayout;

import com.kurdish.roleplay.R;

import java.util.ArrayList;
import java.util.List;
import java.util.Random;

public class LoadingScreen {

    private Activity activity;
    private ConstraintLayout mainLayout;
    private ProgressBar progressBar;
    private TextView progressPercent;
    private TextView loadingText;
    private View dot1, dot2, dot3;
    private EpicEffectsView effectsView;

    private Handler handler;
    private Runnable progressRunnable;
    private int progress = 0;
    private static final int TOTAL_DURATION = 4000;
    private static final int UPDATE_INTERVAL = 40;


    public LoadingScreen(Activity activity) {
        this.activity = activity;

        mainLayout = (ConstraintLayout) activity.getLayoutInflater()
                .inflate(R.layout.loadingscreen, null);
        activity.addContentView(mainLayout,
                new ConstraintLayout.LayoutParams(-1, -1));

        initializeViews();
        setupAnimations();
        startProgressAnimation();
    }

    private void initializeViews() {
        progressBar = mainLayout.findViewById(R.id.progressBarr);
        progressPercent = mainLayout.findViewById(R.id.progressPercent);
        loadingText = mainLayout.findViewById(R.id.loadingText);
        dot1 = mainLayout.findViewById(R.id.dot1);
        dot2 = mainLayout.findViewById(R.id.dot2);
        dot3 = mainLayout.findViewById(R.id.dot3);

        FrameLayout effectsLayer = mainLayout.findViewById(R.id.effectsLayer);
        if (effectsLayer != null) {
            effectsView = new EpicEffectsView(activity);
            effectsLayer.addView(effectsView, new FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT
            ));
        }

        handler = new Handler(Looper.getMainLooper());
    }

    private void setupAnimations() {
        Animation dotAnimation = AnimationUtils.loadAnimation(activity, R.anim.loading_dots);
        dot1.startAnimation(dotAnimation);

        Animation dotAnimation2 = AnimationUtils.loadAnimation(activity, R.anim.loading_dots);
        dotAnimation2.setStartOffset(200);
        dot2.startAnimation(dotAnimation2);

        Animation dotAnimation3 = AnimationUtils.loadAnimation(activity, R.anim.loading_dots);
        dotAnimation3.setStartOffset(400);
        dot3.startAnimation(dotAnimation3);

        ImageView loadingIcon = mainLayout.findViewById(R.id.loadingIcon);
        Animation rotateAnimation =
                AnimationUtils.loadAnimation(activity, R.anim.rotate_animation);
        loadingIcon.startAnimation(rotateAnimation);
    }

    private void startProgressAnimation() {
        progressRunnable = new Runnable() {
            @Override
            public void run() {
                if (progress < 100) {
                    progress++;
                    updateProgress(progress);
                    updateLoadingText(progress);
                    handler.postDelayed(this, UPDATE_INTERVAL);
                } else {
                    onLoadingComplete();
                }
            }
        };

        handler.postDelayed(progressRunnable, 500);
    }

    private void updateProgress(int progress) {
        progressBar.setProgress(progress);
        progressPercent.setText(progress + "%");
    }

    private boolean mIntegrityChecking = false;

    public void setIntegrityChecking(boolean checking) {
        mIntegrityChecking = checking;
    }

    public void setStatusText(final String text) {
        if (loadingText != null && text != null) {
            loadingText.setText(text);
        }
    }

    private void updateLoadingText(int progress) {
        if (mIntegrityChecking) return;
        String[] loadingMessages = {
                "กำลังโหลดทรัพยากร...",
                "กำลังเตรียมระบบเกม...",
                "กำลังโหลดโมเดลและแผนที่...",
                "ใกล้พร้อมแล้ว...",
                "กำลังเชื่อมต่อเซิร์ฟเวอร์..."
        };

        int messageIndex = progress / 20;
        if (messageIndex < loadingMessages.length) {
            loadingText.setText(loadingMessages[messageIndex]);
        }
    }

    private void onLoadingComplete() {
        // Keep loading screen up until native CNetGame starts connecting (prevents Rockstar copyright & offline menu flash)
        if (loadingText != null) {
            loadingText.setText("กำลังเชื่อมต่อเซิร์ฟเวอร์...");
        }
    }

    public void hide() {
        if (mainLayout.getVisibility() == View.GONE) return;
        if (handler != null && progressRunnable != null) {
            handler.removeCallbacks(progressRunnable);
        }

        Animation fadeOut = AnimationUtils.loadAnimation(activity, R.anim.fade_out);
        fadeOut.setAnimationListener(new Animation.AnimationListener() {
            @Override
            public void onAnimationStart(Animation animation) { }

            @Override
            public void onAnimationEnd(Animation animation) {
                if (effectsView != null) effectsView.stop();
                if (dot1 != null) dot1.clearAnimation();
                if (dot2 != null) dot2.clearAnimation();
                if (dot3 != null) dot3.clearAnimation();
                mainLayout.setVisibility(View.GONE);
            }

            @Override
            public void onAnimationRepeat(Animation animation) { }
        });
        mainLayout.startAnimation(fadeOut);
    }

    public void show() {
        mainLayout.setVisibility(View.VISIBLE);
        progress = 0;
        progressBar.setProgress(0);
        startProgressAnimation();
    }

    public void destroy() {
        if (effectsView != null) effectsView.stop();
        hide();
        handler = null;
        progressRunnable = null;
    }

    private static class EpicEffectsView extends View {
        private static class Spark {
            float x, y, vy, vx, size, alpha;
            int color;
        }

        private static class Bolt {
            final Path path = new Path();
            float alpha = 0f;
            int color;
        }

        private final Paint bgPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint ringPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint gridPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint arcPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private float ringAngle = 0f;
        private final Paint sparkPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint boltGlowPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint boltCorePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint flashPaint = new Paint();

        private final List<Spark> sparks = new ArrayList<>();
        private final List<Bolt> bolts = new ArrayList<>();
        private final Random rng = new Random();

        private float shock1 = 0.0f;
        private float shock2 = 0.5f;
        private float flashAlpha = 0.0f;
        private long lastBoltMs = 0;
        private boolean running = true;
        private int lastW = 0, lastH = 0;

        EpicEffectsView(Context context) {
            super(context);
            setLayerType(View.LAYER_TYPE_SOFTWARE, null);

            ringPaint.setStyle(Paint.Style.STROKE);

            gridPaint.setStyle(Paint.Style.STROKE);
            gridPaint.setStrokeWidth(1.2f);
            gridPaint.setColor(Color.parseColor("#38BDF8"));
            gridPaint.setAlpha(18);

            arcPaint.setStyle(Paint.Style.STROKE);
            arcPaint.setStrokeCap(Paint.Cap.ROUND);

            boltGlowPaint.setStyle(Paint.Style.STROKE);
            boltGlowPaint.setStrokeCap(Paint.Cap.ROUND);
            boltGlowPaint.setStrokeJoin(Paint.Join.ROUND);
            boltGlowPaint.setMaskFilter(new BlurMaskFilter(18f, BlurMaskFilter.Blur.NORMAL));

            boltCorePaint.setStyle(Paint.Style.STROKE);
            boltCorePaint.setStrokeCap(Paint.Cap.ROUND);
            boltCorePaint.setStrokeJoin(Paint.Join.ROUND);
            boltCorePaint.setColor(Color.WHITE);
        }

        void stop() {
            running = false;
        }

        @Override
        protected void onSizeChanged(int w, int h, int oldw, int oldh) {
            super.onSizeChanged(w, h, oldw, oldh);
            lastW = w;
            lastH = h;
            if (w <= 0 || h <= 0) return;

            bgPaint.setShader(new RadialGradient(
                    w * 0.5f, h * 0.5f, Math.max(w, h) * 0.75f,
                    new int[]{Color.parseColor("#0D1B3E"), Color.parseColor("#070C1D"), Color.parseColor("#03050B")},
                    new float[]{0f, 0.55f, 1f},
                    Shader.TileMode.CLAMP
            ));

            sparks.clear();
            int[] palette = {
                    Color.parseColor("#38BDF8"),
                    Color.parseColor("#FDE047"),
                    Color.parseColor("#60A5FA"),
                    Color.parseColor("#FFFFFF")
            };
            for (int i = 0; i < 56; i++) {
                Spark s = new Spark();
                resetSpark(s, w, h, true);
                s.color = palette[i % palette.length];
                sparks.add(s);
            }
        }

        private void resetSpark(Spark s, int w, int h, boolean randomY) {
            s.x = rng.nextFloat() * w;
            s.y = randomY ? rng.nextFloat() * h : h + rng.nextFloat() * 40f;
            s.vy = 1.2f + rng.nextFloat() * 2.8f;
            s.vx = (rng.nextFloat() - 0.5f) * 0.9f;
            s.size = 2.0f + rng.nextFloat() * 4.5f;
            s.alpha = 0.35f + rng.nextFloat() * 0.65f;
        }

        private void spawnBolt(int w, int h) {
            Bolt b = new Bolt();
            b.alpha = 1.0f;
            b.color = rng.nextBoolean() ? Color.parseColor("#38BDF8") : Color.parseColor("#FDE047");

            float startX = w * (0.12f + rng.nextFloat() * 0.76f);
            float startY = 0f;
            float endX = w * (0.15f + rng.nextFloat() * 0.70f);
            float endY = h * (0.55f + rng.nextFloat() * 0.40f);

            b.path.moveTo(startX, startY);
            int segs = 10;
            for (int i = 1; i <= segs; i++) {
                float t = (float) i / segs;
                float px = startX + (endX - startX) * t + (i < segs ? (rng.nextFloat() - 0.5f) * (w * 0.08f) : 0f);
                float py = startY + (endY - startY) * t;
                b.path.lineTo(px, py);
                if (i > 2 && i < segs - 1 && rng.nextFloat() < 0.35f) {
                    b.path.moveTo(px, py);
                    b.path.lineTo(px + (rng.nextFloat() - 0.5f) * (w * 0.09f), py + h * 0.09f);
                    b.path.moveTo(px, py);
                }
            }
            bolts.add(b);
            flashAlpha = 0.16f;
        }

        @Override
        protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            if (lastW <= 0 || lastH <= 0) return;

            canvas.drawRect(0, 0, lastW, lastH, bgPaint);

            // Subtle HUD grid lines
            float step = Math.max(64f, lastW / 16f);
            for (float gx = 0; gx < lastW; gx += step) {
                canvas.drawLine(gx, 0, gx, lastH, gridPaint);
            }
            for (float gy = 0; gy < lastH; gy += step) {
                canvas.drawLine(0, gy, lastW, gy, gridPaint);
            }

            float cx = lastW * 0.5f;
            float cy = lastH * 0.5f;
            float maxR = Math.max(lastW, lastH) * 0.52f;

            // Counter-rotating energy arcs around center
            ringAngle = (ringAngle + 0.65f) % 360f;
            float rOuter = Math.min(lastW, lastH) * 0.42f;
            float rInner = Math.min(lastW, lastH) * 0.34f;
            arcPaint.setColor(Color.parseColor("#38BDF8"));
            arcPaint.setAlpha(75);
            arcPaint.setStrokeWidth(3.0f);
            canvas.drawArc(cx - rOuter, cy - rOuter, cx + rOuter, cy + rOuter, ringAngle, 75f, false, arcPaint);
            canvas.drawArc(cx - rOuter, cy - rOuter, cx + rOuter, cy + rOuter, ringAngle + 180f, 75f, false, arcPaint);

            arcPaint.setColor(Color.parseColor("#FDE047"));
            arcPaint.setAlpha(65);
            arcPaint.setStrokeWidth(2.2f);
            canvas.drawArc(cx - rInner, cy - rInner, cx + rInner, cy + rInner, -ringAngle * 1.3f, 55f, false, arcPaint);
            canvas.drawArc(cx - rInner, cy - rInner, cx + rInner, cy + rInner, -ringAngle * 1.3f + 180f, 55f, false, arcPaint);

            // Expanding shockwaves
            shock1 = (shock1 + 0.0085f) % 1.0f;
            shock2 = (shock2 + 0.0085f) % 1.0f;
            drawShockwave(canvas, cx, cy, maxR, shock1, Color.parseColor("#38BDF8"));
            drawShockwave(canvas, cx, cy, maxR, shock2, Color.parseColor("#FDE047"));

            // Rising embers
            for (Spark s : sparks) {
                s.y -= s.vy;
                s.x += s.vx;
                if (s.y < -20f) resetSpark(s, lastW, lastH, false);
                sparkPaint.setColor(s.color);
                sparkPaint.setAlpha((int) (s.alpha * 220));
                canvas.drawCircle(s.x, s.y, s.size, sparkPaint);
            }

            // Periodic lightning strikes
            long now = android.os.SystemClock.uptimeMillis();
            if (now - lastBoltMs > 650 + rng.nextInt(650)) {
                lastBoltMs = now;
                spawnBolt(lastW, lastH);
            }

            for (int i = bolts.size() - 1; i >= 0; i--) {
                Bolt b = bolts.get(i);
                b.alpha -= 0.065f;
                if (b.alpha <= 0f) {
                    bolts.remove(i);
                    continue;
                }
                int a = (int) (b.alpha * 255);
                boltGlowPaint.setColor(b.color);
                boltGlowPaint.setAlpha(a);
                boltGlowPaint.setStrokeWidth(10f * b.alpha + 2f);
                canvas.drawPath(b.path, boltGlowPaint);

                boltCorePaint.setAlpha(a);
                boltCorePaint.setStrokeWidth(3.0f * b.alpha + 0.8f);
                canvas.drawPath(b.path, boltCorePaint);
            }

            if (flashAlpha > 0.005f) {
                flashPaint.setColor(Color.WHITE);
                flashPaint.setAlpha((int) (flashAlpha * 255));
                canvas.drawRect(0, 0, lastW, lastH, flashPaint);
                flashAlpha *= 0.82f;
            }

            if (running) {
                postInvalidateOnAnimation();
            }
        }

        private void drawShockwave(Canvas canvas, float cx, float cy, float maxR, float t, int color) {
            float r = maxR * t;
            int alpha = (int) ((1.0f - t) * 110);
            if (alpha <= 0) return;
            ringPaint.setColor(color);
            ringPaint.setAlpha(alpha);
            ringPaint.setStrokeWidth(4.5f * (1.0f - t) + 1.0f);
            canvas.drawCircle(cx, cy, r, ringPaint);
        }
    }
}
