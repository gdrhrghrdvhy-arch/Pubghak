package com.tiffany.loader;

import android.content.Context;
import java.io.File;

public class VirtualCore {
    private Context ctx;
    private String pkg;
    private LogCallback cb;

    public interface LogCallback { void onLog(String line); }

    public VirtualCore(Context c) { this.ctx = c; }

    public void setLogCallback(LogCallback cb) { this.cb = cb; }
    public void setPackageName(String p) { this.pkg = p; }

    private void log(String s) { if (cb != null) cb.onLog(s); }

    public void installFromAssets(String assetApk) {
        File out = new File(ctx.getFilesDir(), "virtual/apks/" + pkg + ".apk");
        AssetUtil.copyAsset(ctx, assetApk, out);
        log("installed " + assetApk + " → " + out.getAbsolutePath());
    }

    public void launch() {
        // здесь вызываешь VirtualEngine из ShitJumpingVM / NestSpace
        // например: VirtualEngine.get().launch(pkg, 0);
        log("VirtualEngine.launch(" + pkg + ")");
    }
}
