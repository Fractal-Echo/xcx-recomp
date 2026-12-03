// Battle results (XCX_BATTLE_RESULTS, the Game tab's row): original | streamlined. Streamlined shows the EXP gained for
// a second after the last enemy falls, then the Battle Spoils window, and the Rank Up, Art and Skill notices once that
// is closed. The game's own order opens the window on top of the EXP when the fight has no notices, and after the last
// of them when it has.
//
// The battle manager (*(main+0x1e0cc38)) has a step at +0x2e8, run by main+0x68c00: 1 fighting, 2-10 the battle's end,
// 11-12 from the moment the Battle Spoils window is asked for (step 10, in the same call) until it is closed, 0 no
// battle. Step 8 waits until two menu pieces show no more notice: the Rank Up banner, and the Art / Skill Acquired
// notices. The hooks (recomp/battle_results.py) answer those two questions themselves, "yes" until DELAY_US after the
// battle's end began and "no" from then on, and skip the updates of those two pieces from the battle's end until the
// window is closed, so none starts that the window would then cover. They keep their queue and go on after it. A notice
// already on screen then is not saved: what shows it goes on without the update, which moves it with its character and
// frees it when it is done. The name cards (the EXP gained, Class Rank Up) are left alone: they play as in the game,
// and what is not done when the window opens plays under it.
// What the notices announce is given by the game, not by the notice.
//
// A fight that left no spoils has no window and is the game's own throughout.
#include "cfg.h"
#include "host.h"
#include <stdint.h>
#include <string.h>

extern const char rt_game_name[];

enum {
    BATTLE = 0x1e0cc38,             // the battle manager's pointer
    STEP = 0x2e8,                   // in it, u32
    GROUPS = 0x1f7ac48 + 0x14508,   // the spoils manager's count of enemies that left something, u32
    NOTICE_DONE = 0x148,            // u8 in either piece: what its update returns
    DELAY_US = 1000000,
};

static int on;               // streamlined
static uint64_t base;        // main's, set before on
static int64_t end_us;       // world clock when the battle's end began, plus 1; 0 while there is none
static unsigned cfg_seen = ~0u;

int rt_battle_results_available(void) { return !strcmp(rt_game_name, "2.0.0"); }   // the build the hooks are for

// Every present: the setting, read again when the settings change.
void rt_battle_results_update(void) {
    if (!base) {
        const RtLoaded *m = rt_battle_results_available() ? ldr_module(0) : NULL;
        if (!m) return;
        base = m->base;
    }
    // A hook already past its look at on can store end_us after a switch to Original, so this is every present's.
    if (!__atomic_load_n(&on, __ATOMIC_RELAXED)) __atomic_store_n(&end_us, 0, __ATOMIC_RELAXED);
    unsigned v = cfg_version();
    if (v == cfg_seen) return;
    cfg_seen = v;
    int want = !strcmp(cfg_value("XCX_BATTLE_RESULTS"), "streamlined");
    if (want == on) return;
    rt_log("battle results: %s", want ? "streamlined" : "original");
    __atomic_store_n(&on, want, __ATOMIC_RELEASE);
}

// The rest runs in the hooks, on the game's threads. Which ones was not traced and does not matter: all they share is
// end_us, and two hooks that start, or clear and start, the second at the same moment differ by a frame at most.

// 1 = a battle's end that left spoils. The banner and the notices exist all through a fight, so a hook here sees step 1
// (or 0) and forgets the last battle's end before the next one.
static int at_end(void) {
    if (!__atomic_load_n(&on, __ATOMIC_ACQUIRE)) return 0;
    uint64_t b = *(volatile uint64_t *)(base + BATTLE);
    if (!b || *(volatile uint32_t *)(b + STEP) < 2) {
        __atomic_store_n(&end_us, 0, __ATOMIC_RELAXED);
        return 0;
    }
    return *(volatile uint32_t *)(base + GROUPS) > 0;
}

// Counted in game time (frame_step_world_us steps once a present, at most 1/15 s), so a suspend or a hitch does not use
// the second up.
static int delay_over(void) {
    int64_t t = __atomic_load_n(&end_us, __ATOMIC_RELAXED), w = frame_step_world_us();
    if (w < 0) return 1;   // no clock: no delay
    if (!t) __atomic_store_n(&end_us, t = w + 1, __ATOMIC_RELAXED);
    return w + 1 - t >= DELAY_US;
}

// The two questions: 1 = answered here (bit 0 of w0: a notice is still up, keep waiting).
int rt_battle_results_ask(Cpu *c) {
    if (!at_end()) return 0;
    c->x[0] = !delay_over();
    return 1;
}

// The update of the Rank Up banner or of the Acquired notices: 1 = skipped this frame.
int rt_battle_results_hold(Cpu *c) {
    if (!at_end()) return 0;
    delay_over();   // the second starts with the battle's end, not with step 8
    c->x[0] = *(volatile uint8_t *)(c->x[0] + NOTICE_DONE);
    return 1;
}
