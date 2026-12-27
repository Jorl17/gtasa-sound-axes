/* Tests AppRecipes.SoundAxes with a stand-in camera and three callers that use the axis orders of CLEO, MoonLoader and
 * Live Traffic Radio. With a path as argument, also loads that plugin and checks that its imports are replaced. */
#include <stdint.h>
#include <stdio.h>
static uint32_t test_camera[8];
#define CAMERA ((uintptr_t)test_camera)
static void *test_scripts, *test_vehicles;
#define ACTIVE_SCRIPTS (&test_scripts)
#define VEHICLE_POOL (&test_vehicles)
static int test_state;
static uint8_t test_running, test_paused;
#define CUTSCENE_STATE (&test_state)
#define CUTSCENE_RUNNING (&test_running)
#define CUTSCENE_NAME "FINAL2A"
#define GAME_PAUSED (&test_paused)
#define SOUND_AXES_TEST
#include "sound_axes.c"

static Vec got_pos, got_vel, got_front, got_top, got_channel;
static int got_vel_null, failures;
static BOOL WINAPI fake_listener(const Vec *p, const Vec *v, const Vec *f, const Vec *t) {
    got_pos = *p; got_front = *f; got_top = *t; got_vel_null = !v;
    if (v) got_vel = *v;
    return TRUE;
}
static BOOL WINAPI fake_channel(DWORD c, const Vec *p, const Vec *o, const Vec *v) {
    (void)c; (void)o; (void)v;
    got_channel = *p;
    return TRUE;
}
static int same(Vec a, float x, float y, float z) { return a.v[0] == x && a.v[1] == y && a.v[2] == z; }
static void check(const char *what, int ok) {
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

/* Run the code that replaced the comparison, and return whether the radio pauses. The registers must not change. */
static int radio_pauses(int *registers_kept) {
    int pauses, a = 11, c = 22, d = 33;
    __asm__ volatile("call _radio_must_pause\n setne %%bl\n movzbl %%bl, %%ebx" : "=b"(pauses), "+a"(a), "+c"(c), "+d"(d) : : "cc", "memory");
    *registers_kept = a == 11 && c == 22 && d == 33;
    return pauses;
}

int main(int argc, char **argv) {
    float m[16] = {1, 0, 0, 0, 0, 0.8f, -0.6f, 0, 0, 0.6f, 0.8f, 0, 2495, -1687, 13, 0};
    test_camera[5] = (uint32_t)(uintptr_t)m;
    GetTempPathA(sizeof g_log_path - 30, g_log_path);
    strcat(g_log_path, "sound_axes_test.log");
    for (int i = 0; i < 3; i++) g_users[i] = (User){.listener = fake_listener, .channel = fake_channel};
    g_user_count = MAX_MODULES; /* no search for modules in this part */

    const Vec cleo = {{-1687, 13, 2495}}, moon = {{2495, -1687, 13}}, radio = {{2495, 13, -1687}};
    const Vec cleo_car = {{-1680, 14, 2500}}, moon_car = {{2500, -1680, 14}}, radio_car = {{2500, 14, -1680}};
    const Vec up_first = {{0, 0, 1}}, speed = {{1, 2, 3}};
    const Vec *pos[] = {&cleo, &moon, &radio}, *car[] = {&cleo_car, &moon_car, &radio_car};
    const char *names[] = {"CLEO order", "MoonLoader order", "Live Traffic Radio order"};

    channel_0(1, &cleo_car, NULL, NULL);
    check("a channel is unchanged before the order is known", same(got_channel, -1680, 14, 2500));
    for (int i = 0; i < 3; i++) {
        LISTENERS[i](pos[i], i == 2 ? &speed : NULL, &up_first, &up_first);
        CHANNELS[i](1, car[i], NULL, NULL);
        check(names[i], same(got_pos, 2495, 13, -1687) && same(got_front, 0, -0.6f, 0.8f) &&
                            same(got_top, 0, 0.8f, 0.6f) && same(got_channel, 2500, 14, -1680));
        check("  speed is kept", i == 2 ? same(got_vel, 1, 2, 3) : got_vel_null);
    }
    g_users[0].known = 0;
    m[12] = m[13] = 5; /* x and y are the same, so two orders fit */
    listener_0(&(Vec){{5, 13, 5}}, NULL, &up_first, &up_first);
    check("an ambiguous position is not used", !g_users[0].known);

    int kept;
    check("the radio plays", !radio_pauses(&kept) && kept);
    test_paused = 1;
    check("the radio pauses in the menu as before", radio_pauses(&kept) && kept);
    test_paused = 0; test_state = 1;
    check("the radio pauses while a cutscene loads", radio_pauses(&kept) && kept);
    test_state = 2; test_running = 1;
    check("the radio pauses in a cutscene", radio_pauses(&kept) && kept);
    g_users[0].is_cleo = 1;
    channel_0(1, &cleo_car, NULL, NULL);
    check("a gang song is too far away to hear", same(got_channel, FAR_AWAY, FAR_AWAY, FAR_AWAY));
    channel_1(1, &moon_car, NULL, NULL);
    check("the birds stay where they are", same(got_channel, 2500, 14, -1680));
    test_state = 0; test_running = 0;
    g_users[0].known = 1;
    channel_0(1, &cleo_car, NULL, NULL);
    check("after the cutscene the song is back in its place", same(got_channel, 2500, 14, -1680) && !radio_pauses(&kept));
    g_users[0].is_cleo = 0;

    static uint8_t cars[3 * VEHICLE_SIZE];
    static const uint8_t flags[3] = {0x80, 0x05, 0x07};
    Pool pool = {cars, flags, 3};
    Script gang = {.name = "GangsWi"}, other = {.next = &gang, .name = "main"};
    test_vehicles = &pool;
    check("no scripts, no gang car", !gang_car());
    test_scripts = &other;
    gang.locals[GANG_CAR] = -1;
    check("the script has no car", !gang_car());
    gang.locals[GANG_CAR] = 0x01020300;
    check("a version number is not a car", !gang_car());
    gang.locals[GANG_CAR] = 0x105;
    check("the script has a car", gang_car() == cars + VEHICLE_SIZE);
    gang.locals[GANG_CAR] = 0x104;
    check("a car that was deleted", !gang_car());
    gang.locals[GANG_CAR] = 0x80;
    check("a free place in the pool", !gang_car());
    gang.locals[GANG_CAR] = 0x105;
    remove_radio_from_gang_car();
    memcpy(gang.name, "Other", 6);
    check("another script", !gang_car());

    if (argc > 1 && strstr(argv[1], "LiveTrafficRadio")) {
        /* It cannot run outside the game, so we load it without starting it. */
        uint8_t *radio = (uint8_t *)LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES), *code = radio + RADIO_PAUSE_CHECK;
        pause_radio_in_cutscenes();
        check("the real Live Traffic Radio asks us", radio && code[0] == 0xE8 && code + 5 + *(int32_t *)(code + 1) == (uint8_t *)(void *)radio_must_pause &&
                                                         code[5] == 0x90 && code[6] == 0x90 && code[7] == 0x0F && code[8] == 0x85);
    } else if (argc > 1) {
        g_user_count = 0;
        HMODULE bass = LoadLibraryA("bass.dll"), mod = LoadLibraryA(argv[1]);
        find_users();
        void **place = mod ? import_of(mod, "BASS_Set3DPosition") : NULL;
        check("the plugin's import is replaced", place && *place == (void *)LISTENERS[0]);
        check("the original is the one of bass.dll", g_users[0].listener == (SetListener)(void *)GetProcAddress(bass, "BASS_Set3DPosition"));
        find_users();
        check("a second search adds nothing", g_user_count == 1);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
