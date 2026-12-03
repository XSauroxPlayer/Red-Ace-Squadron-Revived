/* Red Ace Squadron: what the port changes in the game (acenet_client_release.exe), without touching the files on disk.

   - Build: acenet_client_release.exe 1.09 (PE time stamp 0x49f85dc7, the 2009 "Pro" installer), loaded at its fixed
     base 0x400000.
   - The game reads and writes its files in its own folder (redace.ini, characters.ini, SopwithErrorLog.txt). Its
     registry keys (HKLM\Software\SmallRockets\...) go to registry.ini (registry.c).
   - Window: in front with the keyboard focus when it is created.
   - Widescreen: the 3D adapts to any display mode by itself and the menus are stretched over it (640x480 HTML pages);
     the Video Options page lists every mode we offer, and a new pilot starts in the monitor's shape (widescreen()).
*/
#include "dd.h"
#include "game.h"
#include "present.h"
#include "registry.h"

static char g_dir[MAX_PATH];            /* the game folder */

static HANDLE (WINAPI *real_CreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static void (WINAPI *real_OutputDebugStringA)(LPCSTR);
static HWND (WINAPI *real_CreateWindowExA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);

static HANDLE WINAPI my_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp,
                                    DWORD flags, HANDLE tmpl)
{
    HANDLE h = real_CreateFileA(name, access, share, sa, disp, flags, tmpl);
    if (h == INVALID_HANDLE_VALUE) log_debug("open %s failed: %lu", name, GetLastError());
    else log_trace("open %s", name);
    return h;
}

static void WINAPI my_OutputDebugStringA(LPCSTR s)
{
    char buf[512];
    lstrcpynA(buf, s ? s : "", sizeof buf);
    for (char *e = buf + lstrlenA(buf); e > buf && (e[-1] == '\n' || e[-1] == '\r'); ) *--e = 0;
    log_debug("game: %s", buf);
}

/* ---- window ---- */

static void bring_to_front(HWND hwnd)
{
    HWND fg = GetForegroundWindow();
    DWORD fg_thread = fg ? GetWindowThreadProcessId(fg, NULL) : 0, me = GetCurrentThreadId();
    /* Windows lets a process take the foreground only in some cases: sharing the input state of the thread that
       has it lifts the restriction */
    BOOL attached = fg_thread && fg_thread != me && AttachThreadInput(me, fg_thread, TRUE);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    if (attached) AttachThreadInput(me, fg_thread, FALSE);
}

static HWND WINAPI my_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                                     HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    HWND hwnd = real_CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
    log_debug("CreateWindowExA(ex 0x%lx, %s, \"%s\", style 0x%lx, %d,%d %dx%d) = %p, error %lu", ex,
              HIWORD(cls) ? cls : "#atom", HIWORD(title) ? title : "", style, x, y, w, h, hwnd, hwnd ? 0 : GetLastError());
    if (hwnd && !(style & WS_CHILD)) bring_to_front(hwnd);
    return hwnd;
}

/* ---- builds ---- */

typedef struct {
    DWORD timestamp;
    const char *name;
    DWORD all_modes_jne1, all_modes_jne2;   /* Video Options: the jumps that leave a mode out of the page */
    DWORD load_width;                       /* mov [esp+24h], 800: the mode of a pilot without one, 800x600 */
    DWORD new_width;                        /* push 800: a new pilot's mode, 800x600 */
    DWORD menu_mode[2];                     /* push 480, push 640: the menus' mode at start and after a mission */
} Build;

static const Build builds[] = {
    { 0x49f85dc7, "acenet_client_release.exe 1.09 (2009)", 0x43f3f8, 0x43f401, 0x437c15, 0x43b2da, { 0x401bd5, 0x43c2be } },
};

/* same-length code patch, only over the bytes we expect */
static BOOL patch(DWORD va, const BYTE *want, const BYTE *put, int n)
{
    BYTE *p = (BYTE *)(ULONG_PTR)va;
    if (memcmp(p, want, n)) {
        log_line("patch at %08lx: unexpected bytes, skipped", va);
        return FALSE;
    }
    DWORD old;
    VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(p, put, n);
    VirtualProtect(p, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, n);
    return TRUE;
}

/* The Video Options page lists only 640x480, 800x600, 1024x768 and 1280x1024 (cmp eax, 0x500 / cmp [esi+4], ebp
   then jne to the empty line): with the two jumps gone every mode of the list is a link. */
static BOOL patch_push(DWORD va, DWORD want, DWORD put)
{
    BYTE a[5] = { 0x68 }, b[5] = { 0x68 };
    memcpy(a + 1, &want, 4);
    memcpy(b + 1, &put, 4);
    return patch(va, a, b, 5);
}

static void widescreen(const Build *b, const char *ini)
{
    static const BYTE jne1[] = { 0x0f, 0x85, 0x64, 0, 0, 0 }, jne2[] = { 0x0f, 0x85, 0x5b, 0, 0, 0 };
    static const BYTE nops[] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
    if (patch(b->all_modes_jne1, jne1, nops, 6) && patch(b->all_modes_jne2, jne2, nops, 6))
        log_debug("widescreen: every mode is a link in Video Options");

    /* A pilot flies in the mode chosen in Options (videowidth / videoheight in characters.ini), 800x600 until then:
       on a monitor wider than 4:3, a new pilot gets the monitor's shape 600 lines high instead (1432x600 on 21:9) */
    int w = ddraw_wide_width(600);
    if (!w) return;
    BYTE mov800[] = { 0xc7, 0x44, 0x24, 0x24, 0x20, 0x03, 0, 0 }, mov_wide[8];
    BYTE push800[] = { 0x68, 0x20, 0x03, 0, 0 }, push_wide[5];
    memcpy(mov_wide, mov800, 4);
    memcpy(mov_wide + 4, &w, 4);
    push_wide[0] = 0x68;
    memcpy(push_wide + 1, &w, 4);
    if (patch(b->load_width, mov800, mov_wide, 8) && patch(b->new_width, push800, push_wide, 5))
        log_line("widescreen: a new pilot flies at %dx600", w);

    /* The menus run at 640x480; [display] menus=wide runs them in the same wide mode, the game stretching its
       640x480 pages over it */
    char menus[16];
    GetPrivateProfileStringA("display", "menus", "wide", menus, sizeof menus, ini);
    if (lstrcmpiA(menus, "wide")) return;
    for (int i = 0; i < 2; i++)
        if (!patch_push(b->menu_mode[i], 480, 600) || !patch_push(b->menu_mode[i] + 5, 640, w)) return;
    log_line("widescreen: menus at %dx600", w);
}

void game_init(HMODULE game, const char *dir, const char *ini)
{
    lstrcpynA(g_dir, dir, sizeof g_dir);
    BYTE *base = (BYTE *)game;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    const Build *b = NULL;
    for (int i = 0; i < ARRAYSIZE(builds); i++)
        if (builds[i].timestamp == nt->FileHeader.TimeDateStamp) b = &builds[i];
    if (b) {
        log_line("Red Ace Squadron, %s", b->name);
        widescreen(b, ini);
    }
    else log_line("unknown game executable (time stamp 0x%08lx)", nt->FileHeader.TimeDateStamp);

    registry_init(game, dir);
    hook_iat(game, "KERNEL32.dll", "CreateFileA", my_CreateFileA, (void **)&real_CreateFileA);
    hook_iat(game, "USER32.dll", "CreateWindowExA", my_CreateWindowExA, (void **)&real_CreateWindowExA);
    if (g_log_level >= 2)
        hook_iat(game, "KERNEL32.dll", "OutputDebugStringA", my_OutputDebugStringA, (void **)&real_OutputDebugStringA);
}
