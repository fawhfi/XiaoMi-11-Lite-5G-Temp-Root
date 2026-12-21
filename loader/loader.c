/* ksu-absloader — 把 .ko 里未导出的未定义符号改写成 /proc/kallsyms 的
 * 运行期绝对地址（SHN_ABS），再调 init_module() 加载。
 * Freestanding aarch64，无 libc，静态链接。
 * usage: absloader <module.ko> [--dry]
 */
typedef unsigned long u64;
typedef long s64;
typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned short u16;

static inline long sc(long n, long a, long b, long c, long d, long e, long f) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a;
    register long x1 __asm__("x1") = b;
    register long x2 __asm__("x2") = c;
    register long x3 __asm__("x3") = d;
    register long x4 __asm__("x4") = e;
    register long x5 __asm__("x5") = f;
    __asm__ volatile("svc #0" : "+r"(x0)
                     : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
                     : "memory");
    return x0;
}
#define SYS_openat 56
#define SYS_close 57
#define SYS_read 63
#define SYS_write 64
#define SYS_mmap 222
#define SYS_init_module 105
#define SYS_exit 93

static long out_fd = 1;

static u64 slen(const char *s) { u64 n = 0; while (s[n]) n++; return n; }
static void outs(const char *s) { sc(SYS_write, out_fd, (long)s, (long)slen(s), 0, 0, 0); }
static void outhex(u64 v) {
    char b[19]; int i = 18; b[18] = 0;
    if (!v) { outs("0"); return; }
    while (v && i) { int d = (int)(v & 15); b[--i] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v >>= 4; }
    outs(&b[i]);
}
static void outdec(long v) {
    char b[24]; int i = 23; b[23] = 0;
    if (v < 0) { outs("-"); v = -v; }
    if (!v) { outs("0"); return; }
    while (v && i) { b[--i] = (char)('0' + v % 10); v /= 10; }
    outs(&b[i]);
}

static int streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

/* 把进度写进文件：内核卡死后 pty 里未刷出的输出会丢，文件不会 */
static void logmark(const char *s) {
    long fd = sc(SYS_openat, -100, (long)"/data/local/tmp/ksu-init.log",
                 0x441 /*O_WRONLY|O_CREAT|O_APPEND*/, 0644, 0, 0);
    if (fd < 0) return;
    sc(53 /*fchmodat*/, -100, (long)"/data/local/tmp/ksu-init.log", 0644, 0, 0, 0);
    sc(SYS_write, fd, (long)s, (long)slen(s), 0, 0, 0);
    sc(SYS_write, fd, (long)"\n", 1, 0, 0, 0);
    sc(SYS_close, fd, 0, 0, 0, 0, 0);
}

static u8 *map(u64 len) {
    long r = sc(SYS_mmap, 0, (long)len, 3 /*RW*/, 0x22 /*PRIVATE|ANON*/, -1, 0);
    return (u8 *)r;
}
static long slurp(const char *path, u8 *buf, u64 cap) {
    long fd = sc(SYS_openat, -100 /*AT_FDCWD*/, (long)path, 0, 0, 0, 0);
    if (fd < 0) return fd;
    u64 off = 0;
    for (;;) {
        if (off >= cap) { sc(SYS_close, fd, 0, 0, 0, 0, 0); return -28; }
        long r = sc(SYS_read, fd, (long)(buf + off), (long)(cap - off), 0, 0, 0);
        if (r < 0) { sc(SYS_close, fd, 0, 0, 0, 0, 0); return r; }
        if (r == 0) break;
        off += (u64)r;
    }
    sc(SYS_close, fd, 0, 0, 0, 0, 0);
    return (long)off;
}

#define MAXSYM 400000
static char *kname[MAXSYM];
static u64 kaddr[MAXSYM];
static char ktype[MAXSYM];
static long knsym = 0;

static int parse_kallsyms(u8 *b, u64 len) {
    u64 i = 0;
    while (i < len && knsym < MAXSYM) {
        u64 addr = 0; int any = 0;
        while (i < len && b[i] != ' ') {
            u8 c = b[i++];
            u64 d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else break;
            addr = (addr << 4) | d; any = 1;
        }
        while (i < len && b[i] == ' ') i++;
        if (!any || i >= len) break;
        char t = (char)b[i++];
        if (i < len && b[i] == ' ') i++;
        u64 s = i;
        while (i < len && b[i] != '\n') i++;
        if (i > s) {
            b[i] = 0; /* kallsyms 缓冲可写 */
            kname[knsym] = (char *)(b + s);
            kaddr[knsym] = addr;
            ktype[knsym] = t;
            knsym++;
        }
        i++;
    }
    return knsym > 0 ? 0 : -1;
}

/* 找名字匹配的符号；优先全局（大写类型） */
static long lookup(const char *name) {
    long hit = -1;
    for (long i = 0; i < knsym; i++) {
        if (kname[i][0] != name[0]) continue;
        if (!streq(kname[i], name)) continue;
        char t = ktype[i];
        if (t >= 'A' && t <= 'Z') return i;
        if (hit < 0) hit = i;
    }
    return hit;
}

static int exported(const char *name) {
    /* 4.19 + KALLSYMS_ALL: __ksymtab_<name> / __ksymtab_gpl_<name> 在 kallsyms 里 */
    for (long i = 0; i < knsym; i++) {
        const char *k = kname[i];
        if (k[0] != '_' || k[1] != '_' || k[2] != 'k') continue;
        const char *p = 0;
        if (k[3] == 's' && k[4] == 'y' && k[5] == 'm' && k[6] == 't' && k[7] == 'a' && k[8] == 'b' && k[9] == '_')
            p = k + 10;
        else if (k[3] == 's' && k[4] == 'y' && k[5] == 'm' && k[6] == 't' && k[7] == 'a' && k[8] == 'b' && k[9] == '_' &&
                 k[10] == 'g' && k[11] == 'p' && k[12] == 'l' && k[13] == '_')
            p = k + 14;
        if (p && streq(p, name)) return 1;
    }
    return 0;
}

static u64 rd64(u8 *p) { u64 v = 0; for (int i = 7; i >= 0; i--) v = (v << 8) | p[i]; return v; }
static u32 rd32(u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static u16 rd16(u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static void wr64(u8 *p, u64 v) { for (int i = 0; i < 8; i++) p[i] = (u8)(v >> (8 * i)); }
static void wr16(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }

long entry(long argc, char **argv) {
    if (argc < 2) { outs("usage: absloader <module.ko> [--dry]\n"); return 2; }
    int dry = 0;
    const char *args = "";
    for (long i = 2; i < argc; i++) {
        if (streq(argv[i], "--dry")) dry = 1;
        else args = argv[i];
    }

    u8 *kb = map(64UL << 20);
    if ((long)kb < 0) { outs("mmap kallsyms fail\n"); return 3; }
    long klen = slurp("/proc/kallsyms", kb, 64UL << 20);
    if (klen <= 0) { outs("read kallsyms fail "); outdec(klen); outs("\n"); return 3; }
    if (parse_kallsyms(kb, (u64)klen)) { outs("parse kallsyms fail\n"); return 3; }
    outs("kallsyms: "); outdec(knsym); outs(" syms\n");

    u8 *mb = map(32UL << 20);
    if ((long)mb < 0) { outs("mmap module fail\n"); return 2; }
    long mlen = slurp(argv[1], mb, 32UL << 20);
    if (mlen <= 0) { outs("read module fail "); outdec(mlen); outs(" "); outs(argv[1]); outs("\n"); return 2; }

    if (rd32(mb) != 0x464c457f || mb[4] != 2) { outs("not ELF64\n"); return 2; }
    u64 shoff = rd64(mb + 0x28);
    u16 shentsize = rd16(mb + 0x3a);
    u16 shnum = rd16(mb + 0x3c);
    u64 symoff = 0, symsz = 0, stroff = 0, strsz = 0;
    int have_sym = 0;
    for (u16 i = 0; i < shnum; i++) {
        u8 *sh = mb + shoff + (u64)i * shentsize;
        if (rd32(sh + 4) == 2) { /* SHT_SYMTAB */
            symoff = rd64(sh + 24); symsz = rd64(sh + 32);
            u32 link = rd32(sh + 40);
            u8 *shl = mb + shoff + (u64)link * shentsize;
            stroff = rd64(shl + 24); strsz = rd64(shl + 32);
            have_sym = 1;
            break;
        }
    }
    if (!have_sym || !symsz) { outs("no symtab\n"); return 2; }

    long nundef = 0, npatched = 0, nexported = 0, nmissing = 0;
    for (u64 o = 0; o + 24 <= symsz; o += 24) {
        u8 *s = mb + symoff + o;
        u16 shndx = rd16(s + 6);
        u32 nm = rd32(s);
        if (shndx != 0 || nm == 0) continue;
        if (stroff + nm >= stroff + strsz) continue;
        char *name = (char *)(mb + stroff + nm);
        nundef++;
        if (exported(name)) { nexported++; continue; }
        long idx = lookup(name);
        if (idx < 0) {
            outs("missing: "); outs(name); outs("\n");
            nmissing++;
            continue;
        }
        if (dry) {
            outs("would patch "); outs(name); outs(" -> 0x"); outhex(kaddr[idx]); outs("\n");
        }
        wr64(s + 8, kaddr[idx]);
        wr16(s + 6, 0xfff1); /* SHN_ABS */
        npatched++;
    }
    outs("undef="); outdec(nundef);
    outs(" exported="); outdec(nexported);
    outs(" patched="); outdec(npatched);
    outs(" missing="); outdec(nmissing);
    outs("\n");
    if (nmissing) return 4;
    if (dry) { outs("dry run, not loading\n"); return 0; }

    logmark("loader: calling init_module");
    long r = sc(SYS_init_module, (long)mb, mlen, (long)args, 0, 0, 0);
    logmark(r < 0 ? "loader: init_module failed" : "loader: init_module returned 0");
    outs("init_module -> "); outdec(r);
    if (r < 0) { outs(" (errno "); outdec(-r); outs(")"); }
    outs("\n");
    return r < 0 ? 5 : 0;
}

__asm__(".global _start\n"
        "_start:\n"
        "  mov x29, #0\n"
        "  mov x30, #0\n"
        "  ldr x0, [sp]\n"
        "  add x1, sp, #8\n"
        "  bl entry\n"
        "  mov x8, #93\n"
        "  svc #0\n");
