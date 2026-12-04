// runtime/cheats.c on its own, for tests/cheats_state_test.py: reads cheats-enabled.txt from the mods folder given as
// argv[1] (state_read) and prints one "line <text>" per switched-on cheat, with the tab shown as "|". Everything the
// file needs from the rest of the port is stubbed here; the cheat thread and the patch sets are never started.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include CHEATS_SOURCE   // runtime/cheats.c, see the test: it is built from a copy without its #embed

static const char *mods_dir;
static const RtLoaded main_module = {.name = "main"};

// With --code-store leak|clear as the only arguments: two cheats run twice through the interpreter with code_store as
// the code hook. A sets r0 (and with "clear" sets it back to 0); B is a mixed cheat whose one word is at main+0x310 and
// writes it with offset register 0. Prints "log <text>" per log line and "shadow <value>" for B's word.
static int no_read(void *ctx, uint64_t a, void *out, int n) { (void)ctx, (void)a, (void)out, (void)n; return 0; }
static int no_write(void *ctx, uint64_t a, const void *in, int n) { (void)ctx, (void)a, (void)in, (void)n; return 0; }

static int code_store_case(int clear) {
    const char *text = clear ? "[A]\n40000000 00000000 00000008\n40000000 00000000 00000000\n"
                               "[B]\n04000000 00000310 0000000C\n"
                             : "[A]\n40000000 00000000 00000008\n[B]\n04000000 00000310 0000000C\n";
    Source s = {.name = "mod"};
    if (!cheat_parse(text, strlen(text), &s.cheats) || s.cheats.count != 2) return 2;
    for (int k = 0; k < s.cheats.count; k++) s.cheats.cheats[k].enabled = 1;
    static uint64_t addr[1] = {0x310};
    static uint32_t shadow[1];
    CodeCheat code[2] = {{.set = -1, .on = -1}, {.set = -1, .on = -1, .nwords = 1, .addr = addr, .shadow = shadow}};
    s.code = code;
    CheatEnv env = {.read = no_read, .write = no_write, .code = code_store, .ctx = &s};
    for (int pass = 0; pass < 2; pass++) cheat_run(&s.cheats, &env);   // two passes: the line comes once
    printf("shadow %x\n", shadow[0]);
    cheat_free(&s.cheats);
    return 0;
}

const char *romfs_mods_dir(void) { return mods_dir; }
void rt_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    printf("log ");
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}
int cfg_bool(const char *name) { (void)name; return 0; }
const RtGuestLayout *mem_layout(void) { return NULL; }
int mem_frozen(uint64_t a) { (void)a; return 0; }
const RtLoaded *ldr_module(int i) { return i == 0 ? &main_module : NULL; }
const RtConfig *rt_config(void) { return NULL; }
void rt_mods_shutdown(void) {}
int rt_patch_set(const char *name) { (void)name; return -1; }
void rt_patch_switch(int set, int on) { (void)set; (void)on; }
void rt_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    exit(2);
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--code-store")) return code_store_case(!strcmp(argv[2], "clear"));
    if (argc < 2) return 2;
    mods_dir = argv[1];
    state_read();
    for (int i = 0; i < nstate; i++) {
        printf("line ");
        for (const char *p = state[i]; *p; p++) putchar(*p == '\t' ? '|' : *p);
        printf("\n");
    }
    return 0;
}
