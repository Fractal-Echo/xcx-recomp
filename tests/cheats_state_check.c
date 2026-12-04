// runtime/cheats.c on its own, for tests/cheats_state_test.py: reads cheats-enabled.txt from the mods folder given as
// argv[1] (state_read) and prints one "line <text>" per switched-on cheat, with the tab shown as "|". Everything the
// file needs from the rest of the port is stubbed here; the cheat thread and the patch sets are never started.
//
// With "clash" after the folder: five code cheats A to E of one source, as the setup built them. A, B and C all clash
// with each other (as Damage Dealt x4, x16 and One-Hit Kill do), E clashes with A only, D with nothing
// (tools/cheats.py clashes). The cheats-enabled.txt in the folder says which are on at load; then the steps given
// after "clash" run in order: "+<name>" switches a cheat on, "-<name>" off, "?<name>" prints its clashes. Prints
// "on <names>" after the load and after each step.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include CHEATS_SOURCE   // runtime/cheats.c, see the test: it is built from a copy without its #embed

static const char *mods_dir;

const char *romfs_mods_dir(void) { return mods_dir; }
void rt_log(const char *fmt, ...) { (void)fmt; }
int cfg_bool(const char *name) { (void)name; return 0; }
const RtGuestLayout *mem_layout(void) { return NULL; }
int mem_frozen(uint64_t a) { (void)a; return 0; }
const RtLoaded *ldr_module(int i) { (void)i; return NULL; }
const RtConfig *rt_config(void) { return NULL; }
void rt_mods_shutdown(void) {}
static int patch_sets;
int rt_patch_set(const char *name) { (void)name; return patch_sets++; }
void rt_patch_switch(int set, int on) { (void)set; (void)on; }
void rt_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    exit(2);
}

#define CLASH_SOURCE "test"
static const char clash_text[] = "[A]\n04000000 00001000 11111111\n[B]\n04000000 00001000 22222222\n"
                                 "[C]\n04000000 00001000 33333333\n[D]\n04000000 00002000 44444444\n"
                                 "[E]\n04000000 00001000 55555555\n";

static void status_add(const char *key, const char *content, const char *kind, const char *note) {
    status = realloc(status, (size_t)(nstatus + 1) * sizeof *status);
    StatusLine *l = &status[nstatus++];
    snprintf(l->key, sizeof l->key, "%s", key);
    snprintf(l->content, sizeof l->content, "%s", content);
    snprintf(l->kind, sizeof l->kind, "%s", kind);
    l->buttons = 0;
    l->note = strdup(note);
}

// The status line the setup writes for a code cheat of clash_text: its name hash and the hash of its words.
static void status_code(const char *name, const char *words, char key[9]) {
    char id[64], content[9];
    int n = snprintf(id, sizeof id, CLASH_SOURCE "/%s", name);
    snprintf(key, 9, "%08X", fnv(id, (size_t)n));
    snprintf(content, sizeof content, "%08X", fnv(words, strlen(words)));
    status_add(key, content, "code", "");
}

static void print_on(void) {
    printf("on");
    for (int k = 0; k < sources[0].cheats.count; k++)
        if (sources[0].cheats.cheats[k].enabled) printf(" %s", sources[0].cheats.cheats[k].name);
    printf("\n");
}

static int clash_main(int argc, char **argv) {
    char key[5][9], note[32];
    static const char *const words[5] = {"04000000 00001000 11111111", "04000000 00001000 22222222",
                                         "04000000 00001000 33333333", "04000000 00002000 44444444",
                                         "04000000 00001000 55555555"};
    for (int k = 0; k < 5; k++) status_code((const char[]){(char)('A' + k), 0}, words[k], key[k]);
    static const int pairs[4][2] = {{0, 1}, {0, 2}, {1, 2}, {0, 4}};   // A-B, A-C, B-C, A-E
    for (int p = 0; p < 4; p++) {
        snprintf(note, sizeof note, "%s %s", key[pairs[p][0]], key[pairs[p][1]]);
        status_add("0000CC00", "0000CC00", "clash", note);
    }
    state_read();
    add_source(CLASH_SOURCE, clash_text, sizeof clash_text - 1);
    loaded();
    print_on();
    for (int i = 3; i < argc; i++) {
        int row = -1;
        for (int k = 0; k < sources[0].cheats.count; k++)
            if (!strcmp(sources[0].cheats.cheats[k].name, argv[i] + 1)) row = k;
        if (row < 0) return 3;
        if (argv[i][0] == '?') {
            char names[256];
            int n = cheats_clash_names(row, names, sizeof names);
            printf("clashes %d %s\n", n, names);
            continue;
        }
        cheats_set(row, argv[i][0] == '+');
        print_on();
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    mods_dir = argv[1];
    if (argc > 2 && !strcmp(argv[2], "clash")) return clash_main(argc, argv);
    state_read();
    for (int i = 0; i < nstate; i++) {
        printf("line ");
        for (const char *p = state[i]; *p; p++) putchar(*p == '\t' ? '|' : *p);
        printf("\n");
    }
    return 0;
}
