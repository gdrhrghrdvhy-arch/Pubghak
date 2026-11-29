Button btnLaunch = new Button(this);
btnLaunch.setText("2 · LAUNCH GAME");
btnLaunch.setOnClickListener(v -> {
    if (gameRunning) { log("game already running."); return; }
    vcore = new VirtualCore(this);
    vcore.setLogCallback(this::log);
    vcore.setPackageName("com.tencent.ig");      // сначала pkg
    vcore.installFromAssets("base.apk");         // потом apk
    vcore.launch();
    gameRunning = true;
    log("PUBG launched. auto-attaching cheat...");

    // авто-инжект без кнопки
    new Thread(() -> {
        boolean ok = Injector.waitAndInject("com.tencent.ig", "libUE4.so", "cheat.so");
        ui.post(() -> {
            cheatAttached = ok;
            log(ok ? "cheat auto-attached. menu active." : "auto-attach failed.");
        });
    }).start();
});
