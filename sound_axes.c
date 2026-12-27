/* AppRecipes.SoundAxes.asi 1.2.0: lets the mods of GTA San Andreas that play 3D sound through bass.dll work together.
 *
 * All mods in the game share one BASS listener. CLEO, MoonLoader and Live Traffic Radio each set it every frame, and
 * each one writes the axes of the game in a different order. A sound of one mod is then heard from the listener of
 * another, at a wrong place and distance.
 *
 * We put our own functions in place of BASS_Set3DPosition and BASS_ChannelSet3DPosition in the import table of every
 * loaded module that uses them. When a module sets the listener, we compare the position with the position of the game
 * camera to find the axis order of that module. We then write every position in one order: x, z, y.
 *
 * The script GangsWithMusic of Busy Pedestrians plays the songs of a gang in one car at a time. We remove the radio of
 * Live Traffic Radio from that car while the script uses it, so that only one song plays there.
 *
 * These mods do not know when a cutscene plays, so a radio nearby was heard in it. During a cutscene, Live Traffic Radio pauses
 * as it does in the menu, and we move the 3D sounds of scripts, for example the songs of a gang, too far away to be heard.
 *
 * AppRecipes.SoundAxes.log, next to the .asi, contains the modules and the axis order of each one. */

#include <windows.h>
#include "plugin_log.h"
#include <math.h>
#include <psapi.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float v[3]; } Vec;
typedef BOOL(WINAPI *SetListener)(const Vec *pos, const Vec *vel, const Vec *front, const Vec *top);
typedef BOOL(WINAPI *SetChannel)(DWORD channel, const Vec *pos, const Vec *orient, const Vec *vel);

#ifndef CAMERA
#define CAMERA 0xB6F028 /* CCamera TheCamera in the 1.0 US executable */
#endif
#define CLOSE_ENOUGH 2.0f /* metres between the listener and the camera */

#define MAX_MODULES 4

typedef struct {
    HMODULE module;
    SetListener listener;
    SetChannel channel;
    int is_cleo;  /* CLEO sets the listener once per frame, in the main thread, after the scripts */
    int known;    /* the axis order was found */
    int order[3]; /* order[i] is the game axis in component i */
} User;

static User g_users[MAX_MODULES];
static int g_user_count;
static char g_log_path[MAX_PATH];

static const int ORDERS[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
static const int OUR_ORDER[3] = {0, 2, 1};

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log_path, format, args);
    va_end(args);
}

/* Return the rows of the camera matrix (right, forward, up, position), four floats each, or NULL. */
static const float *camera_matrix(void) {
    return *(const float *const *)(CAMERA + 0x14);
}

static Vec in_our_order(const float *game) {
    return (Vec){{game[OUR_ORDER[0]], game[OUR_ORDER[1]], game[OUR_ORDER[2]]}};
}

/* Convert a vector of the module to our order. NULL means "leave unchanged" in BASS, so we keep it. */
static const Vec *convert(const User *user, const Vec *in, Vec *out) {
    float game[3];
    if (!in) return NULL;
    for (int i = 0; i < 3; i++) game[user->order[i]] = in->v[i];
    *out = in_our_order(game);
    return out;
}

/* Find the only axis order that puts the listener at the camera. */
static void find_order(User *user, const Vec *pos, const float *camera) {
    int found = -1, matches = 0;
    for (int o = 0; o < 6; o++) {
        float distance = 0;
        for (int i = 0; i < 3; i++) distance = fmaxf(distance, fabsf(pos->v[i] - camera[ORDERS[o][i]]));
        if (distance < CLOSE_ENOUGH) {
            found = o;
            matches++;
        }
    }
    if (matches != 1) return;
    char name[MAX_PATH] = "";
    memcpy(user->order, ORDERS[found], sizeof user->order);
    user->known = 1;
    GetModuleFileNameA(user->module, name, sizeof name);
    const char *file = strrchr(name, '\\');
    log_line("%s uses the order %c, %c, %c.", file ? file + 1 : name, 'x' + user->order[0], 'x' + user->order[1],
             'x' + user->order[2]);
}

typedef struct Script {
    struct Script *next, *previous;
    char name[8];
    uint8_t *base, *ip;
    uint8_t stack[0x24];
    int locals[32];
} Script;
_Static_assert(offsetof(Script, locals) == 0x3C, "the locals of a script are at 0x3C");
typedef struct { uint8_t *items; const uint8_t *flags; int size; } Pool;

#ifndef ACTIVE_SCRIPTS
#define ACTIVE_SCRIPTS 0xA8B42C  /* CTheScripts::pActiveScripts */
#define VEHICLE_POOL 0xB74494    /* CPools::ms_pVehiclePool */
#endif
#ifndef CUTSCENE_STATE
#define CUTSCENE_STATE 0xB5F84C   /* int, 0: no cutscene is loaded or loading */
#define CUTSCENE_RUNNING 0xB5F851 /* bool */
#define CUTSCENE_NAME 0xBC3F0C
#define GAME_PAUSED 0xB7CB48      /* bool: CTimer::m_CodePause */
#endif
#define FAR_AWAY 1e6f /* metres */

/* This is also true while the next part of a cutscene loads, so the radio does not come back in between. */
static int in_cutscene(void) { return *(const volatile int *)CUTSCENE_STATE || *(const volatile uint8_t *)CUTSCENE_RUNNING; }

static void log_cutscene(void) {
    static int was;
    int is = in_cutscene();
    if (is && !was) log_line("Cutscene %.8s: the radios and the songs of scripts are silent.", (const char *)CUTSCENE_NAME);
    was = is;
}

/* Live Traffic Radio pauses when this is not 0. It runs instead of a comparison, so the code after it reads the flags and expects
 * every register to be unchanged. */
__asm__(".globl _radio_must_pause\n_radio_must_pause:\n pushl %eax\n pushl %ecx\n pushl %edx\n call _radio_is_paused\n"
        " testl %eax, %eax\n popl %edx\n popl %ecx\n popl %eax\n ret\n");
void radio_must_pause(void);
__attribute__((used)) int __cdecl radio_is_paused(void) { return *(const volatile uint8_t *)GAME_PAUSED || in_cutscene(); }

#define RADIO_PAUSE_CHECK 0x2796Bu /* cmp byte [0xB7CB48], 0 and jne, in the update of Live Traffic Radio 2.0 */
static void pause_radio_in_cutscenes(void) {
    static const uint8_t CHECK[] = {0x80, 0x3D, 0x48, 0xCB, 0xB7, 0x00, 0x00, 0x0F, 0x85};
    static int done;
    uint8_t *code = done ? NULL : (uint8_t *)GetModuleHandleA("LiveTrafficRadio.SA.asi");
    DWORD protection;
    if (!code) return;
    done = 1;
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(code + ((const IMAGE_DOS_HEADER *)code)->e_lfanew);
    if (nt->OptionalHeader.SizeOfImage < RADIO_PAUSE_CHECK + sizeof CHECK || memcmp(code += RADIO_PAUSE_CHECK, CHECK, sizeof CHECK) ||
        !VirtualProtect(code, 7, PAGE_EXECUTE_READWRITE, &protection)) {
        log_line("Live Traffic Radio is another version, so it also plays in cutscenes.");
        return;
    }
    int32_t offset = (int32_t)((uint8_t *)(void *)radio_must_pause - (code + 5));
    code[0] = 0xE8;
    memcpy(code + 1, &offset, sizeof offset);
    code[5] = code[6] = 0x90;
    VirtualProtect(code, 7, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 7);
}

#define VEHICLE_SIZE 0xA18
#define GANG_CAR 29 /* the local of GangsWithMusic with the handle of the car, -1 or another number when there is none */

/* Return the car in which the script GangsWithMusic plays a song, or NULL. */
static void *gang_car(void) {
    const Script *script = *(const Script *const *)ACTIVE_SCRIPTS;
    /* A script name has room for seven letters. */
    for (int i = 0; script && i < 4096 && _strnicmp(script->name, "GangsWithMusic", 7); i++) script = script->next;
    const Pool *pool = *(const Pool *const *)VEHICLE_POOL;
    if (!script || !pool || _strnicmp(script->name, "GangsWithMusic", 7)) return NULL;
    int handle = script->locals[GANG_CAR], index = handle >> 8;
    if (index < 0 || index >= pool->size || (handle & 0x80) || pool->flags[index] != (uint8_t)handle) return NULL;
    return pool->items + index * VEHICLE_SIZE;
}

/* Live Traffic Radio looks for cars without a radio several times per second, so we do this in every frame. */
static void remove_radio_from_gang_car(void) {
    static void *last;
    void *car = gang_car();
    HMODULE radio = car ? GetModuleHandleA("LiveTrafficRadio.SA.asi") : NULL;
    if (!radio) return;
    char(__cdecl *has_radio)(void *) = (char(__cdecl *)(void *))(void *)GetProcAddress(radio, "LTR_HasEntityRadio");
    char(__cdecl *remove_radio)(void *) = (char(__cdecl *)(void *))(void *)GetProcAddress(radio, "LTR_RemoveEntityRadio");
    if (!has_radio || !remove_radio || !has_radio(car)) return;
    remove_radio(car);
    if (car != last) log_line("Removed the radio of a car that plays a gang song.");
    last = car;
}

static void find_users(void);

static BOOL set_listener(User *user, const Vec *pos, const Vec *vel, const Vec *front, const Vec *top) {
    static unsigned calls;
    const float *camera = camera_matrix();
    /* A mod can load after us, so we look for new modules at call 1, 2, 4, 8 and so on. */
    calls++;
    if ((calls & (calls - 1)) == 0) find_users();
    if (camera && pos && !user->known) find_order(user, pos, camera + 12);
    if (user->is_cleo) {
        remove_radio_from_gang_car();
        log_cutscene();
    }
    if (!camera || !pos || !user->known) return user->listener(pos, vel, front, top);
    Vec p, v, f = in_our_order(camera + 4), t = in_our_order(camera + 8);
    return user->listener(convert(user, pos, &p), convert(user, vel, &v), &f, &t);
}

static BOOL set_channel(User *user, DWORD channel, const Vec *pos, const Vec *orient, const Vec *vel) {
    Vec p, o, v;
    if (user->is_cleo && pos && in_cutscene()) {
        p = (Vec){{FAR_AWAY, FAR_AWAY, FAR_AWAY}};
        return user->channel(channel, &p, NULL, NULL);
    }
    if (!user->known) return user->channel(channel, pos, orient, vel);
    return user->channel(channel, convert(user, pos, &p), convert(user, orient, &o), convert(user, vel, &v));
}

/* One pair of functions per module, so that we know which module calls. */
#define USER_FUNCTIONS(n)                                                                                  \
    static BOOL WINAPI listener_##n(const Vec *p, const Vec *v, const Vec *f, const Vec *t) {              \
        return set_listener(&g_users[n], p, v, f, t);                                                      \
    }                                                                                                      \
    static BOOL WINAPI channel_##n(DWORD c, const Vec *p, const Vec *o, const Vec *v) {                    \
        return set_channel(&g_users[n], c, p, o, v);                                                       \
    }
USER_FUNCTIONS(0)
USER_FUNCTIONS(1)
USER_FUNCTIONS(2)
USER_FUNCTIONS(3)
static const SetListener LISTENERS[MAX_MODULES] = {listener_0, listener_1, listener_2, listener_3};
static const SetChannel CHANNELS[MAX_MODULES] = {channel_0, channel_1, channel_2, channel_3};

/* Return the place in the import table of the module that contains the address of a function of bass.dll, or NULL. */
static void **import_of(HMODULE module, const char *function) {
    uint8_t *base = (uint8_t *)module;
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress || !dir->Size) return NULL;
    for (const IMAGE_IMPORT_DESCRIPTOR *d = (const IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); d->Name; d++) {
        if (_stricmp((const char *)(base + d->Name), "bass.dll") || !d->OriginalFirstThunk) continue;
        const IMAGE_THUNK_DATA32 *names = (const IMAGE_THUNK_DATA32 *)(base + d->OriginalFirstThunk);
        void **addresses = (void **)(base + d->FirstThunk);
        for (int i = 0; names[i].u1.AddressOfData; i++) {
            if (names[i].u1.Ordinal & IMAGE_ORDINAL_FLAG32) continue;
            const IMAGE_IMPORT_BY_NAME *name = (const IMAGE_IMPORT_BY_NAME *)(base + names[i].u1.AddressOfData);
            if (!strcmp((const char *)name->Name, function)) return &addresses[i];
        }
    }
    return NULL;
}

static int replace(void **place, void *function) {
    DWORD old;
    if (!VirtualProtect(place, sizeof *place, PAGE_READWRITE, &old)) return 0;
    *place = function;
    VirtualProtect(place, sizeof *place, old, &old);
    return 1;
}

static void find_users(void) {
    HMODULE modules[1024];
    DWORD size = 0;
    pause_radio_in_cutscenes();
    if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &size)) return;
    if (size > sizeof modules) size = sizeof modules;
    for (DWORD m = 0; m < size / sizeof *modules && g_user_count < MAX_MODULES; m++) {
        int seen = 0;
        for (int i = 0; i < g_user_count; i++) seen |= g_users[i].module == modules[m];
        if (seen) continue;
        void **listener = import_of(modules[m], "BASS_Set3DPosition");
        void **channel = import_of(modules[m], "BASS_ChannelSet3DPosition");
        if (!listener || !channel) continue;
        User *user = &g_users[g_user_count];
        user->module = modules[m];
        user->is_cleo = modules[m] == GetModuleHandleA("CLEO.asi");
        user->listener = (SetListener)*listener;
        user->channel = (SetChannel)*channel;
        if (!replace(listener, (void *)LISTENERS[g_user_count])) continue;
        if (!replace(channel, (void *)CHANNELS[g_user_count])) {
            replace(listener, (void *)user->listener);
            continue;
        }
        g_user_count++;
    }
}

#ifndef SOUND_AXES_TEST
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        GetModuleFileNameA(module, g_log_path, sizeof g_log_path - 4);
        char *dot = strrchr(g_log_path, '.');
        strcpy(dot ? dot : g_log_path + strlen(g_log_path), ".log");
        find_users();
        log_line("1.2.0 on. Mods with 3D sound at the start: %d.", g_user_count);
    }
    return TRUE;
}
#endif
