package org.flightgear.android;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.util.AttributeSet;
import android.view.MotionEvent;
import android.view.View;

import java.util.ArrayList;
import java.util.List;

/**
 * Vue de pilotage tactile complète pour FlightGear Android.
 *
 * Disposition (mode paysage) :
 *  ┌─────────────────────────────────────────────────────────────┐
 *  │  [Vue] [Cockpit] [Chase] [Tour]     [Paramètres] [Pause]   │  Barre supérieure
 *  ├─────────────────────────────────────────────────────────────┤
 *  │                                                             │
 *  │                                                             │
 *  │                    MANCHE (gauche)                          │
 *  │                     ●                                       │
 *  │                                                             │
 *  │                                                             │
 *  ├─────────────────────────────────────────────────────────────┤
 *  │  PALONNIER (bas centre)          GAZ (droite)               │
 *  │     ◄───────●───────►                ▲                      │
 *  │                              ████████████                     │
 *  │                              ████████████                     │
 *  │                              ████████████                     │
 *  │                              ████████████                     │
 *  │                              ████████████                     │
 *  │                              ▓▓▓▓▓▓▓▓▓▓▓▓                     │  zone inactive
 *  └─────────────────────────────────────────────────────────────┘
 *
 * Propriétés FlightGear contrôlées :
 * - Manche X (roulis)  → /controls/flight/aileron     [-1, 1]
 * - Manche Y (tangage) → /controls/flight/elevator    [-1, 1]
 * - Palonnier (lacet)  → /controls/flight/rudder      [-1, 1]
 * - Gaz                → /controls/engines/engine[0]/throttle [0, 1]
 * - Freins             → /controls/gear/brake-parking  [0, 1]
 * - Caméra             → /sim/current-view/view-number  [0..N]
 */
public class FlightControlsView extends View {

    // Callbacks vers MainActivity pour écrire dans la Property Tree
    public interface ControlsListener {
        void onAileronChanged(float value);      // -1..1
        void onElevatorChanged(float value);     // -1..1
        void onRudderChanged(float value);       // -1..1
        void onThrottleChanged(float value);     // 0..1
        void onBrakeChanged(float value);        // 0..1
        void onViewChanged(int viewIndex);       // 0, 1, 2...
        void onPauseRequested();
        void onSettingsRequested();
    }

    private ControlsListener listener;

    // Zones de contrôle
    private RectF stickArea;       // Manche (gauche, centre vertical)
    private RectF rudderArea;      // Palonnier (bas centre)
    private RectF throttleArea;    // Gaz (droite, centre vertical)
    private RectF topBarArea;      // Barre supérieure (vues, pause, settings)

    // État des contrôles
    private float aileron = 0f;        // -1..1 (roulis)
    private float elevator = 0f;       // -1..1 (tangage)
    private float rudder = 0f;         // -1..1 (lacet)
    private float throttle = 0.3f;     // 0..1 (gaz)
    private float brake = 0f;          // 0..1 (frein parking)

    // Touch tracking
    private int stickPointerId = -1;
    private int rudderPointerId = -1;
    private int throttlePointerId = -1;

    // Config visuelle
    private final Paint paintBg = new Paint();
    private final Paint paintStickBase = new Paint();
    private final Paint paintStickKnob = new Paint();
    private final Paint paintRudderBase = new Paint();
    private final Paint paintRudderKnob = new Paint();
    private final Paint paintThrottleBg = new Paint();
    private final Paint paintThrottleFg = new Paint();
    private final Paint paintText = new Paint();
    private final Paint paintButton = new Paint();
    private final Paint paintButtonText = new Paint();

    private int viewCount = 5; // Cockpit, Chase, Tower, etc.
    private int currentView = 0;

    private float dpScale;

    public FlightControlsView(Context context) {
        this(context, null);
    }

    public FlightControlsView(Context context, AttributeSet attrs) {
        super(context, attrs);
        init(context);
    }

    private void init(Context context) {
        dpScale = context.getResources().getDisplayMetrics().density;

        // Couleurs
        paintBg.setColor(0x80000000);          // Fond semi-transparent
        paintStickBase.setColor(0x60FFFFFF);   // Base manche
        paintStickBase.setStyle(Paint.Style.FILL);
        paintStickKnob.setColor(0xFFFFFFFF);   // Poignée manche
        paintStickKnob.setStyle(Paint.Style.FILL);
        paintStickKnob.setAntiAlias(true);

        paintRudderBase.setColor(0x60FFFFFF);
        paintRudderBase.setStyle(Paint.Style.FILL);
        paintRudderKnob.setColor(0xFFFFFFFF);
        paintRudderKnob.setStyle(Paint.Style.FILL);
        paintRudderKnob.setAntiAlias(true);

        paintThrottleBg.setColor(0x60FFFFFF);
        paintThrottleBg.setStyle(Paint.Style.FILL);
        paintThrottleFg.setColor(0xFF00FF00);  // Vert gaz
        paintThrottleFg.setStyle(Paint.Style.FILL);

        paintText.setColor(0xFFFFFFFF);
        paintText.setTextSize(14 * dpScale);
        paintText.setAntiAlias(true);
        paintText.setTextAlign(Paint.Align.CENTER);

        paintButton.setColor(0x80444444);
        paintButton.setStyle(Paint.Style.FILL);
        paintButton.setAntiAlias(true);

        paintButtonText.setColor(0xFFFFFFFF);
        paintButtonText.setTextSize(12 * dpScale);
        paintButtonText.setAntiAlias(true);
        paintButtonText.setTextAlign(Paint.Align.CENTER);
    }

    public void setListener(ControlsListener listener) {
        this.listener = listener;
    }

    public void setThrottle(float value) {
        throttle = Math.max(0f, Math.min(1f, value));
        invalidate();
    }

    public void setViewIndex(int index) {
        currentView = Math.max(0, Math.min(viewCount - 1, index));
        invalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);

        float margin = 24 * dpScale;
        float stickRadius = Math.min(w, h) * 0.18f;
        float rudderWidth = w * 0.35f;
        float rudderHeight = 60 * dpScale;
        float throttleWidth = 60 * dpScale;
        float throttleHeight = h * 0.5f;
        float topBarHeight = 70 * dpScale;

        // Manche - centre gauche, milieu vertical
        float stickCx = margin + stickRadius;
        float stickCy = h / 2f;
        stickArea = new RectF(
                stickCx - stickRadius, stickCy - stickRadius,
                stickCx + stickRadius, stickCy + stickRadius);

        // Palonnier - bas centre
        float rudderCx = w / 2f;
        float rudderCy = h - margin - rudderHeight / 2f;
        rudderArea = new RectF(
                rudderCx - rudderWidth / 2f, rudderCy - rudderHeight / 2f,
                rudderCx + rudderWidth / 2f, rudderCy + rudderHeight / 2f);

        // Gaz - droite, centre vertical
        float throttleCx = w - margin - throttleWidth / 2f;
        float throttleCy = h / 2f;
        throttleArea = new RectF(
                throttleCx - throttleWidth / 2f, throttleCy - throttleHeight / 2f,
                throttleCx + throttleWidth / 2f, throttleCy + throttleHeight / 2f);

        // Barre supérieure
        topBarArea = new RectF(0, 0, w, topBarHeight);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);

        // Fond semi-transparent sur toute la surface
        canvas.drawRect(0, 0, getWidth(), getHeight(), paintBg);

        drawStick(canvas);
        drawRudder(canvas);
        drawThrottle(canvas);
        drawTopBar(canvas);
    }

    private void drawStick(Canvas canvas) {
        float cx = stickArea.centerX();
        float cy = stickArea.centerY();
        float radius = stickArea.width() / 2f;

        // Base
        canvas.drawCircle(cx, cy, radius, paintStickBase);

        // Position du manche (inverse Y car canvas Y vers le bas)
        float knobX = cx + aileron * radius * 0.7f;
        float knobY = cy - elevator * radius * 0.7f;

        // Ligne de repère centrage
        canvas.drawLine(cx, cy - radius * 0.7f, cx, cy + radius * 0.7f, paintStickBase);
        canvas.drawLine(cx - radius * 0.7f, cy, cx + radius * 0.7f, cy, paintStickBase);

        // Poignée
        canvas.drawCircle(knobX, knobY, radius * 0.35f, paintStickKnob);

        // Label
        canvas.drawText("MANCHE", cx, stickArea.bottom + 24 * dpScale, paintText);
    }

    private void drawRudder(Canvas canvas) {
        float cx = rudderArea.centerX();
        float cy = rudderArea.centerY();
        float halfW = rudderArea.width() / 2f;
        float halfH = rudderArea.height() / 2f;

        // Base
        canvas.drawRoundRect(rudderArea, halfH, halfH, paintRudderBase);

        // Position palonnier
        float knobX = cx + rudder * halfW * 0.8f;

        // Repères
        canvas.drawLine(cx - halfW * 0.5f, cy, cx + halfW * 0.5f, cy, paintRudderBase);
        canvas.drawLine(cx, cy - halfH, cx, cy + halfH, paintRudderBase);

        // Poignée
        canvas.drawCircle(knobX, cy, halfH * 0.9f, paintRudderKnob);

        // Label
        canvas.drawText("PALONNIER", cx, rudderArea.bottom + 24 * dpScale, paintText);
    }

    private void drawThrottle(Canvas canvas) {
        float left = throttleArea.left;
        float right = throttleArea.right;
        float top = throttleArea.top;
        float bottom = throttleArea.bottom;
        float height = bottom - top;

        // Fond
        canvas.drawRoundRect(throttleArea, (right - left) / 2f, (right - left) / 2f, paintThrottleBg);

        // Niveau gaz (bas vers haut)
        float fillTop = bottom - throttle * height;
        RectF fillRect = new RectF(left + 4 * dpScale, fillTop + 4 * dpScale,
                right - 4 * dpScale, bottom - 4 * dpScale);
        if (fillRect.top < fillRect.bottom) {
            canvas.drawRoundRect(fillRect, (right - left) / 2f - 4 * dpScale,
                    (right - left) / 2f - 4 * dpScale, paintThrottleFg);
        }

        // Graduations
        for (int i = 0; i <= 10; i++) {
            float y = top + (i / 10f) * height;
            canvas.drawLine(left - 8 * dpScale, y, left, y, paintText);
            if (i % 5 == 0) {
                canvas.drawText(String.valueOf(i * 10) + "%", left - 24 * dpScale, y + 5 * dpScale, paintText);
            }
        }

        // Label
        canvas.save();
        canvas.rotate(-90, throttleArea.centerX(), throttleArea.centerY());
        canvas.drawText("GAZ", throttleArea.centerX(), throttleArea.centerY() + 8 * dpScale, paintText);
        canvas.restore();
    }

    private void drawTopBar(Canvas canvas) {
        float btnW = 90 * dpScale;
        float btnH = 48 * dpScale;
        float spacing = 12 * dpScale;
        float startX = 16 * dpScale;
        float y = topBarArea.centerY();

        String[] views = {"COCKPIT", "CHASE", "TOWER", "FREE", "MAP"};

        for (int i = 0; i < viewCount; i++) {
            float x = startX + i * (btnW + spacing);
            RectF btn = new RectF(x, y - btnH / 2f, x + btnW, y + btnH / 2f);

            paintButton.setColor(i == currentView ? 0xFF00AA00 : 0x80444444);
            canvas.drawRoundRect(btn, 8 * dpScale, 8 * dpScale, paintButton);
            canvas.drawText(views[i], btn.centerX(), btn.centerY() + 5 * dpScale, paintButtonText);
        }

        // Bouton Pause (à droite)
        float pauseX = getWidth() - btnW - 16 * dpScale;
        RectF pauseBtn = new RectF(pauseX, y - btnH / 2f, pauseX + btnW, y + btnH / 2f);
        canvas.drawRoundRect(pauseBtn, 8 * dpScale, 8 * dpScale, paintButton);
        canvas.drawText("PAUSE", pauseBtn.centerX(), pauseBtn.centerY() + 5 * dpScale, paintButtonText);

        // Bouton Settings (à gauche de pause)
        float settingsX = pauseX - btnW - spacing;
        RectF settingsBtn = new RectF(settingsX, y - btnH / 2f, settingsX + btnW, y + btnH / 2f);
        canvas.drawRoundRect(settingsBtn, 8 * dpScale, 8 * dpScale, paintButton);
        canvas.drawText("RÉGLAGES", settingsBtn.centerX(), settingsBtn.centerY() + 5 * dpScale, paintButtonText);
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        int pointerIndex = event.getActionIndex();
        int pointerId = event.getPointerId(pointerIndex);
        float x = event.getX(pointerIndex);
        float y = event.getY(pointerIndex);

        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                if (stickArea.contains(x, y) && stickPointerId == -1) {
                    stickPointerId = pointerId;
                    updateStick(x, y);
                    return true;
                }
                if (rudderArea.contains(x, y) && rudderPointerId == -1) {
                    rudderPointerId = pointerId;
                    updateRudder(x);
                    return true;
                }
                if (throttleArea.contains(x, y) && throttlePointerId == -1) {
                    throttlePointerId = pointerId;
                    updateThrottle(y);
                    return true;
                }
                // Boutons barre supérieure
                if (topBarArea.contains(x, y)) {
                    handleTopBarTouch(x);
                    return true;
                }
                break;

            case MotionEvent.ACTION_MOVE:
                // Parcourir tous les pointeurs actifs
                for (int i = 0; i < event.getPointerCount(); i++) {
                    int pid = event.getPointerId(i);
                    float px = event.getX(i);
                    float py = event.getY(i);
                    if (pid == stickPointerId) {
                        updateStick(px, py);
                    } else if (pid == rudderPointerId) {
                        updateRudder(px);
                    } else if (pid == throttlePointerId) {
                        updateThrottle(py);
                    }
                }
                break;

            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
            case MotionEvent.ACTION_CANCEL:
                if (pointerId == stickPointerId) {
                    stickPointerId = -1;
                    // Retour au centrage progressif (amorti)
                    aileron = 0f;
                    elevator = 0f;
                    notifyControls();
                } else if (pointerId == rudderPointerId) {
                    rudderPointerId = -1;
                    rudder = 0f;
                    notifyControls();
                } else if (pointerId == throttlePointerId) {
                    throttlePointerId = -1;
                    // Gaz reste à sa position
                }
                break;
        }
        return true;
    }

    private void updateStick(float x, float y) {
        float cx = stickArea.centerX();
        float cy = stickArea.centerY();
        float radius = stickArea.width() / 2f * 0.7f;

        float dx = (x - cx) / radius;
        float dy = (cy - y) / radius; // Y inversé

        float dist = (float) Math.sqrt(dx * dx + dy * dy);
        if (dist > 1f) {
            dx /= dist;
            dy /= dist;
        }
        aileron = dx;
        elevator = dy;
        notifyControls();
    }

    private void updateRudder(float x) {
        float cx = rudderArea.centerX();
        float halfW = rudderArea.width() / 2f * 0.8f;
        rudder = Math.max(-1f, Math.min(1f, (x - cx) / halfW));
        notifyControls();
    }

    private void updateThrottle(float y) {
        float top = throttleArea.top;
        float bottom = throttleArea.bottom;
        float height = bottom - top;
        throttle = 1f - Math.max(0f, Math.min(1f, (y - top) / height));
        notifyControls();
    }

    private void handleTopBarTouch(float x) {
        float btnW = 90 * dpScale;
        float spacing = 12 * dpScale;
        float startX = 16 * dpScale;

        // Vues
        for (int i = 0; i < viewCount; i++) {
            float btnX = startX + i * (btnW + spacing);
            if (x >= btnX && x <= btnX + btnW) {
                currentView = i;
                if (listener != null) listener.onViewChanged(i);
                invalidate();
                return;
            }
        }

        // Pause
        float pauseX = getWidth() - btnW - 16 * dpScale;
        if (x >= pauseX && x <= pauseX + btnW) {
            if (listener != null) listener.onPauseRequested();
            return;
        }

        // Settings
        float settingsX = pauseX - btnW - spacing;
        if (x >= settingsX && x <= settingsX + btnW) {
            if (listener != null) listener.onSettingsRequested();
            return;
        }
    }

    private void notifyControls() {
        if (listener != null) {
            listener.onAileronChanged(aileron);
            listener.onElevatorChanged(elevator);
            listener.onRudderChanged(rudder);
            listener.onThrottleChanged(throttle);
            listener.onBrakeChanged(brake);
        }
        invalidate();
    }

    // Centrage automatique du manche (appelé depuis le render loop si nécessaire)
    public void centerStick() {
        if (stickPointerId == -1) {
            aileron *= 0.95f;
            elevator *= 0.95f;
            if (Math.abs(aileron) < 0.01f) aileron = 0f;
            if (Math.abs(elevator) < 0.01f) elevator = 0f;
            notifyControls();
        }
    }
}
