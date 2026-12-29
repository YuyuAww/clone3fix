#include <kpmodule.h>
#include <log.h>
#include <hook.h>
#include <kallsyms.h>
#include <stdint.h>

KPM_NAME("clone3fix");
KPM_VERSION("1.0.0");
KPM_LICENSE("GPL");
KPM_AUTHOR("YuyuAww");
KPM_DESCRIPTION("Make __arm64_sys_clone3 return -ENOSYS so glibc falls back to clone(2)");

extern unsigned long (*kallsyms_lookup_name)(const char *name);
extern int compat_copy_to_user(void *to, const void *from, int n);

static void *s_clone3 = 0;
static volatile int g_enabled = 1;
static volatile uint64_t g_calls = 0;
static int (*p_snprintf)(char *buf, unsigned long size, const char *fmt, ...);

static void before_clone3(hook_fargs1_t *fargs, void *udata)
{
    (void)udata;
    if (!g_enabled) return;
    g_calls = g_calls + 1;
    fargs->skip_origin = 1;
    fargs->ret = (uint64_t)(long)(-38); /* -ENOSYS */
}

static int starts(const char *s, const char *p)
{
    while (*p) {
        if (*s++ != *p++) return 0;
    }
    return 1;
}

static const char *skip_sp(const char *p)
{
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

static long parse_num(const char *p)
{
    long v = 0;
    int any = 0;
    p = skip_sp(p);
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        p++;
        any = 1;
    }
    return any ? v : -1;
}

static unsigned long my_strlen(const char *s)
{
    unsigned long n = 0;
    while (s[n]) n++;
    return n;
}

static long reply(char *out_msg, int outlen, const char *s)
{
    if (!out_msg || outlen <= 0) return 0;
    unsigned long n = my_strlen(s) + 1;
    if (n > (unsigned long)outlen) n = (unsigned long)outlen;
    int r = compat_copy_to_user(out_msg, s, (int)n);
    return (r == (int)n) ? (long)(n - 1) : -14;
}

static long clone3fix_init(const char *args, const char *event, void *reserved)
{
    (void)args;
    (void)event;
    (void)reserved;
    g_enabled = 1;
    g_calls = 0;

    p_snprintf = (void *)kallsyms_lookup_name("snprintf");
    s_clone3 = (void *)kallsyms_lookup_name("__arm64_sys_clone3");
    if (!s_clone3) {
        logke("clone3fix: missing __arm64_sys_clone3\n");
        return -1;
    }
    int err = hook_wrap1(s_clone3, before_clone3, 0, 0);
    logke("clone3fix: init hook err=%d\n", err);
    if (err) return err;
    return 0;
}

static long clone3fix_ctl0(const char *args, char *out_msg, int outlen)
{
    const char *p = skip_sp(args ? args : "");
    char kbuf[192];

    if (starts(p, "status")) {
        if (p_snprintf) {
            p_snprintf(kbuf, sizeof(kbuf),
                       "{\"loaded\":true,\"enabled\":%d,\"calls\":%llu,\"ret\":\"ENOSYS\"}",
                       g_enabled, (unsigned long long)g_calls);
            return reply(out_msg, outlen, kbuf);
        }
        return reply(out_msg, outlen, "{\"loaded\":true}");
    }
    if (starts(p, "enable")) {
        long v = parse_num(p + 6);
        g_enabled = (v == 0) ? 0 : 1;
        return reply(out_msg, outlen, "ok");
    }
    if (starts(p, "disable")) {
        g_enabled = 0;
        return reply(out_msg, outlen, "ok");
    }
    if (starts(p, "reset")) {
        g_calls = 0;
        return reply(out_msg, outlen, "ok");
    }
    return reply(out_msg, outlen, "unknown");
}

static long clone3fix_exit(void *reserved)
{
    (void)reserved;
    if (s_clone3) {
        hook_unwrap_remove(s_clone3, before_clone3, 0, 1);
        s_clone3 = 0;
    }
    logke("clone3fix: exit\n");
    return 0;
}

KPM_INIT(clone3fix_init);
KPM_CTL0(clone3fix_ctl0);
KPM_EXIT(clone3fix_exit);
