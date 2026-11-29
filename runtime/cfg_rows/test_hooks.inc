// Test hooks (runtime/test_hooks.c, docs/testing.md): unattended runs with no controller and no player. Every key in a
// test_*.inc file turns the test hooks on when it is set (to anything but "" or "0"); with none set they cost one
// predicted branch per site. Rows: runtime/cfg_rows/README.md.
CFG_KEY("FAKE_PAD")           // input.c: an SDL virtual gamepad stands in for a controller
CFG_KEY("HIDE_UI")            // test_hooks.c: skip the game's UI draws, for clean pictures
CFG_KEY("INI")                // cfg.c find_ini: read and write that file instead of xcx.ini (environment only)
CFG_KEY("MENU_GEOM")          // ui/option_rows.cpp: log each row's value column as drawn; the plan's click needs it
CFG_KEY("MENU_TEST_CAL")      // ui/menu.cpp: a test plan, one line per action, all in one boot
CFG_KEY("MENU_TEST_CAL_AT")   // the presented frame the plan starts at (default 600)
CFG_KEY("TEST_GPU_NAME")      // ui/menu.cpp: the first graphics card shows under this name (long values in the menu)
