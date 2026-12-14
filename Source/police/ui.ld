/* Same native grid services and the original grid sprite/portrait stage.
 * old_screen deliberately enters the unchanged native vector art hooks. */
hud = 0x14ad100; display = 0x93bcc0; window = 0x93c0a0;
old_screen = 0x1aba000;
orig_cursor = 0x4a9960; orig_badges = 0x5f3c10;
get_key = 0x78b1d0; get_attrib = 0x78fb60;
file_get = 0x7c4d38; file_put = 0x7c4d58;
orig_fill = 0x2a0520; orig_tex = 0x29ba50; orig_line = 0x29ff70;
draw_label = 0x164690; orig_pillar = 0x2a09b0; orig_textbox = 0x2a3310; set_mode = 0x297640;
grid_shown = 0x5ed940; carm_active = 0x3cbc60;
file_open = 0x7c4d48; file_close = 0x7c4d18; file_print = 0x7c4d50;
cross_ndc = 0x14b1178; native_cross = 0x3ca740;

previous_grid = 0x1abbcc0;
grid_original_sprite = 0x299990;

/* Native complete-source grid draw prologue continuation. */
grid_native_resume = 0x36df36;

grid_art_filtered = 0x367730;
grid_gadget_state = 0x944ac0;
grid_screen_map = 0x14bcc80;
grid_set_gadget_menu = 0x5f0430;
grid_reset_screens_resume = 0x5dae05;
grid_open_menu_resume = 0x5f1055;
grid_update_menu_resume = 0x5f6496;
grid_select_gadget = 0x5ea6e0;
grid_find_object = 0x6aa970;
grid_class_derived = 0xfe280;
grid_object_field = 0xe33b0;
grid_set_screen_state = 0x5dce40;
grid_stop_screen = 0x5dcc90;

/* F9 uses fourteen native groups in this build. */
f9_groups = 0x1408178;
f9_string_init = 0x39e9c0;
f9_prefix = 0x1659c0;
hud_menu_selection = 0x14b12c2;
hud_automatic = 0x14b12c1;
hud_guest = 0x14b12ba;
hud_health_original = 0x2aa010;
hud_cross_original = 0x3ca6d0;

original_binoc_scene = 0x44a870;
