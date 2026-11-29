package com.tiffany.loader;

import android.content.Context;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;

public class AssetUtil {
    public static boolean exists(Context ctx, String name) {
        try {
            String[] list = ctx.getAssets().list("");
            if (list == null) return false;
            for (String s : list) if (s.equals(name)) return true;
            return false;
        } catch (Exception e) {
            return false;
        }
    }

    public static void copyAsset(Context ctx, String name, File out) {
        try {
            out.getParentFile().mkdirs();
            try (InputStream in = ctx.getAssets().open(name);
                 FileOutputStream fos = new FileOutputStream(out)) {
                byte[] buf = new byte[8192];
                int n;
                while ((n = in.read(buf)) > 0) fos.write(buf, 0, n);
            }
        } catch (Exception e) {
            e.printStackTrace();
        }
    }
}
