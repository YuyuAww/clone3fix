#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>

#define SC_KPM_LOAD 0x1020
#define SC_KPM_UNLOAD 0x1021
#define SC_KPM_CONTROL 0x1022
#define SC_KPM_LIST 0x1031
#define KPM_NAME "clone3fix"

static long sc4(long cmd, long a1, long a2, long a3, long a4)
{
    return syscall(45, "su", cmd, a1, a2, a3, a4);
}

struct kpm_result {
    unsigned int magic;
    unsigned int size;
    int code;
    char msg[160];
};

static int is_loaded(void)
{
    char buf[8192] = {0};
    sc4(SC_KPM_LIST, (long)buf, (long)sizeof(buf), 0, 0);
    const char *p = buf;
    while (*p) {
        while (*p == '\n' || *p == ' ' || *p == '\t') p++;
        const char *s = p;
        while (*p && *p != '\n') p++;
        size_t len = (size_t)(p - s);
        if (len == strlen(KPM_NAME) && strncmp(s, KPM_NAME, len) == 0) return 1;
    }
    return 0;
}

static int module_load(const char *kpm_path)
{
    if (is_loaded()) {
        printf("already loaded\n");
        return 0;
    }
    struct kpm_result res;
    memset(&res, 0, sizeof(res));
    long r = syscall(45, "su", (long)SC_KPM_LOAD, kpm_path, "", &res, 0L);
    if (r != 0) {
        printf("load failed r=%ld code=%d msg=%s\n", r, res.code, res.msg);
        return -1;
    }
    printf("loaded\n");
    return 0;
}

static int module_unload(void)
{
    if (!is_loaded()) {
        printf("not loaded\n");
        return 0;
    }
    struct kpm_result res;
    memset(&res, 0, sizeof(res));
    long r = syscall(45, "su", (long)SC_KPM_UNLOAD, (long)KPM_NAME, &res, 0L, 0L);
    if (r != 0) {
        printf("unload failed r=%ld code=%d msg=%s\n", r, res.code, res.msg);
        return -1;
    }
    printf("unloaded\n");
    return 0;
}

static int do_ctl(const char *args)
{
    char out[512];
    memset(out, 0, sizeof(out));
    long r = sc4(SC_KPM_CONTROL, (long)KPM_NAME, (long)args, (long)out, (long)sizeof(out));
    printf("ret=%ld out=%s\n", r, out);
    return r < 0 ? -1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: clone3ctl <load <kpm>|unload|loaded|list|ctl <args...>>\n");
        return 2;
    }
    if (strcmp(argv[1], "load") == 0 && argc >= 3) return module_load(argv[2]) == 0 ? 0 : 1;
    if (strcmp(argv[1], "unload") == 0) return module_unload() == 0 ? 0 : 1;
    if (strcmp(argv[1], "loaded") == 0) {
        printf("%s\n", is_loaded() ? "yes" : "no");
        return is_loaded() ? 0 : 1;
    }
    if (strcmp(argv[1], "list") == 0) {
        char buf[8192] = {0};
        sc4(SC_KPM_LIST, (long)buf, (long)sizeof(buf), 0, 0);
        printf("%s\n", buf);
        return 0;
    }
    if (strcmp(argv[1], "ctl") == 0 && argc >= 3) {
        char args[512] = {0};
        for (int i = 2; i < argc; i++) {
            if (i > 2) strncat(args, " ", sizeof(args) - strlen(args) - 1);
            strncat(args, argv[i], sizeof(args) - strlen(args) - 1);
        }
        return do_ctl(args) == 0 ? 0 : 1;
    }
    fprintf(stderr, "usage: clone3ctl <load <kpm>|unload|loaded|list|ctl <args...>>\n");
    return 2;
}
