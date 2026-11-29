#include <jni.h>
#include <android/log.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/uio.h>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <elf.h>
#include <link.h>
#include <dlfcn.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TiffanyInjector", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "TiffanyInjector", __VA_ARGS__)

static uint64_t find_lib_base(pid_t pid, const char* lib) {
    char path[64], line[512];
    snprintf(path, sizeof(path), "/proc/%d/maps", pid);
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    uint64_t base = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, lib)) { base = strtoull(line, NULL, 16); break; }
    }
    fclose(f);
    return base;
}

static uint64_t find_dlopen_addr(pid_t pid) {
    uint64_t base = find_lib_base(pid, "libdl.so");
    if (!base) return 0;
    return base + 0x1A00; // ЗАМЕНИ по IDA для твоей версии Android
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tiffany_loader_Injector_nativeInject(JNIEnv* env, jclass, jint pid, jstring soPath) {
    const char* path = env->GetStringUTFChars(soPath, nullptr);
    LOGI("inject %s into %d", path, pid);

    if (ptrace(PTRACE_ATTACH, pid, NULL, NULL) != 0) { LOGE("attach failed"); return JNI_FALSE; }
    waitpid(pid, NULL, 0);

    uint64_t dlopen_addr = find_dlopen_addr(pid);
    if (!dlopen_addr) { LOGE("no dlopen"); ptrace(PTRACE_DETACH, pid, NULL, NULL); return JNI_FALSE; }

    struct user_pt_regs regs, saved;
    struct iovec io = { &regs, sizeof(regs) };
    ptrace(PTRACE_GETREGSET, pid, (void*)NT_PRSTATUS, &io);
    saved = regs;

    size_t len = strlen(path) + 1;
    uint64_t sp = regs.sp - 0x400;
    struct iovec local = { (void*)path, len };
    struct iovec remote = { (void*)sp, len };
    process_vm_writev(pid, &local, 1, &remote, 1, 0);

    regs.regs[0] = sp;
    regs.regs[1] = 0x2; // RTLD_NOW
    regs.regs[30] = 0;
    regs.pc = dlopen_addr;
    ptrace(PTRACE_SETREGSET, pid, (void*)NT_PRSTATUS, &io);

    ptrace(PTRACE_CONT, pid, NULL, NULL);
    int status; waitpid(pid, &status, 0);

    ptrace(PTRACE_SETREGSET, pid, (void*)NT_PRSTATUS, &(struct iovec){ &saved, sizeof(saved) });
    ptrace(PTRACE_DETACH, pid, NULL, NULL);

    env->ReleaseStringUTFChars(soPath, path);
    LOGI("inject done");
    return JNI_TRUE;
}
