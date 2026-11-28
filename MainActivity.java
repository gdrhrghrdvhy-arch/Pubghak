package com.tiffany.loader;

import android.app.Activity;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.graphics.Color;

public class MainActivity extends Activity {
    private TextView logView;
    private VirtualCore vcore;
    private boolean gameRunning = false;
    private boolean cheatAttached = false;
    private final Handler ui = new Handler(Looper.getMainLooper());

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(48, 64, 48, 48);

        Button btnLog = new Button(this);
        btnLog.setText("1 · LOG / CHECK");
        btnLog.setOnClickListener(v -> {
            log("— status —");
            log("virtual engine : " + (vcore != null ? "OK" : "NOT INIT"));
            log("base.apk       : " + (AssetUtil.exists(this, "base.apk") ? "FOUND" : "MISSING"));
            log("cheat.so       : " + (AssetUtil.exists(this, "cheat.so") ? "FOUND" : "MISSING"));
            log("game process   : " + (gameRunning ? "RUNNING" : "STOPPED"));
            log("cheat hook     : " + (cheatAttached ? "ATTACHED" : "DETACHED"));
            log("— end —\n");
        });

        Button btnLaunch = new Button(this);
        btnLaunch.setText("2 · LAUNCH GAME");
        btnLaunch.setOnClickListener(v -> {
            if (gameRunning) { log("game already running."); return; }
            log("initializing virtual engine...");
            vcore = new VirtualCore(this);
            vcore.setLogCallback(this::log);
            log("unpacking base.apk...");
            vcore.installFromAssets("base.apk");
            vcore.setPackageName("com.tencent.ig");
            vcore.launch();
            gameRunning = true;
            log("PUBG launched inside sandbox.");
        });

        Button btnAttach = new Button(this);
        btnAttach.setText("3 · ATTACH CHEAT");
        btnAttach.setOnClickListener(v -> {
            if (!gameRunning) { log("launch game first."); return; }
            if (cheatAttached) { log("already attached."); return; }
            log("waiting for libUE4.so in game process...");
            new Thread(() -> {
                boolean ok = Injector.waitAndInject("com.tencent.ig", "libUE4.so", "cheat.so");
                ui.post(() -> {
                    cheatAttached = ok;
                    log(ok ? "cheat attached. overlay active." : "attach failed — check offsets / injector.");
                });
            }).start();
        });

        ScrollView scroll = new ScrollView(this);
        logView = new TextView(this);
        logView.setTextColor(Color.parseColor("#00FF66"));
        logView.setTextSize(12);
        logView.setText("tiffany loader ready.\n");
        scroll.addView(logView);

        root.addView(btnLog);
        root.addView(btnLaunch);
        root.addView(btnAttach);
        root.addView(scroll, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));
        setContentView(root);
    }

    private void log(String s) {
        ui.post(() -> logView.append(s + "\n"));
    }
}
