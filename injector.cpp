#include <jni.h>
#include <android/log.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/user.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>

#define LOG_TAG "TiffanyInjector"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// простой ptrace-инжект: attach → mmap в целевом процессе → запись пути → вызов dlopen
// для 64-бит нужно собирать arm64-v8a
static bool ptrace_inject_dlopen(pid_t pid, const char* so_path) {
    if (ptrace(PTRACE_ATTACH, pid, NULL, NULL) != 0) {
        LOGE("PTRACE_ATTACH failed");
        return false;
    }
    waitpid(pid, NULL, 0);

    // сохраняем регистры
    struct user_regs_struct regs, saved;
    ptrace(PTRACE_GETREGS, pid, NULL, &regs);
    saved = regs;

    // ищем адрес dlopen в самом инжектируемом процессе (через /proc/pid/maps + elf)
    // упрощённо: предполагаем, что libdl.so уже загружен и dlopen по известному смещению
    // в реальности нужно распарсить /proc/pid/maps и вычислить базу libdl.so
    unsigned long dlopen_addr = 0; // TODO: вычислить через maps + elf-парсер

    if (dlopen_addr == 0) {
        LOGE("dlopen address not resolved");
        ptrace(PTRACE_DETACH, pid, NULL, NULL);
        return false;
    }

    // mmap память под строку пути
    regs.x8 = 0; // флаги
    regs.x0 = 0; // addr
    regs.x1 = 0x1000; // length
    regs.x2 = PROT_READ | PROT_WRITE;
    regs.x3 = MAP_PRIVATE | MAP_ANONYMOUS;
    regs.x4 = (unsigned long)-1;
    regs.x5 = 0;
    regs.pc = 0; // TODO: адрес syscall mmap в целевом процессе

    // в реальной реализации нужно найти gadget/syscall-адрес и записать путь
    // это скелет — для продакшена используй готовый инжектор (Dobby, And64InlineHook, shadowhook)

    ptrace(PTRACE_SETREGS, pid, NULL, &saved);
    ptrace(PTRACE_DETACH, pid, NULL, NULL);
    return true;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tiffany_loader_Injector_nativeInject(JNIEnv* env, jclass, jint pid, jstring soPath) {
    const char* path = env->GetStringUTFChars(soPath, NULL);
    LOGI("injecting %s into pid %d", path, pid);
    bool ok = ptrace_inject_dlopen(pid, path);
    env->ReleaseStringUTFChars(soPath, path);
    return ok ? JNI_TRUE : JNI_FALSE;
}
