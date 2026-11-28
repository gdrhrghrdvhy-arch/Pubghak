package com.tiffany.loader;

import java.io.BufferedReader;
import java.io.FileReader;

public class Injector {
    static { System.loadLibrary("injector"); }

    // нативный метод: ждёт libUE4.so в /proc/<pid>/maps и делает dlopen cheat.so
    private static native boolean nativeInject(int pid, String soPath);

    public static boolean waitAndInject(String pkg, String targetLib, String cheatLib) {
        File cheatFile = new File("/data/local/tmp/" + cheatLib); // или из filesDir
        for (int i = 0; i < 120; i++) { // ~60 сек
            int pid = findPidByMaps(pkg, targetLib);
            if (pid > 0) {
                return nativeInject(pid, cheatFile.getAbsolutePath());
            }
            try { Thread.sleep(500); } catch (InterruptedException ignored) {}
        }
        return false;
    }

    private static int findPidByMaps(String pkg, String libName) {
        File[] procs = new File("/proc").listFiles();
        if (procs == null) return -1;
        for (File p : procs) {
            if (!p.getName().matches("\\d+")) continue;
            try (BufferedReader br = new BufferedReader(
                    new FileReader(new File(p, "maps")))) {
                String line;
                boolean hasLib = false;
                while ((line = br.readLine()) != null) {
                    if (line.contains(libName)) { hasLib = true; break; }
                }
                if (hasLib) {
                    // проверяем cmdline
                    try (BufferedReader cmd = new BufferedReader(
                            new FileReader(new File(p, "cmdline")))) {
                        String c = cmd.readLine();
                        if (c != null && c.contains(pkg)) return Integer.parseInt(p.getName());
                    }
                }
            } catch (Exception ignored) {}
        }
        return -1;
    }
}
