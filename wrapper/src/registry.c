/* The game's registry keys (HKLM / HKCU \Software\SmallRockets\...) kept in registry.ini in the game folder.

   The game writes them under HKEY_LOCAL_MACHINE, which a normal user cannot write on Windows 10/11, and the port
   keeps everything in its own folder. Only the game's import table is hooked: every other key still goes to the
   Windows registry. Build 1.09 keeps only machinegameid there (a random id made at the first start). */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "log.h"
#include "present.h"
#include "registry.h"

typedef struct {
    char name[128];
    DWORD type, size;
    BYTE *data;
} Value;

typedef struct {
    char path[260];                 /* "HKLM\Software\SmallRockets\..." */
    Value *values;
    int count, cap;
} Key;

static Key *g_keys;
static int g_nkeys, g_capkeys;
static char g_file[MAX_PATH];
static CRITICAL_SECTION g_lock;

/* open handles of ours: HKEY values FAKE_BASE + 4 * slot */
#define FAKE_BASE 0x5241f000u
#define MAX_OPEN 128
static char *g_open[MAX_OPEN];

static LSTATUS (WINAPI *real_RegOpenKeyExA)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
static LSTATUS (WINAPI *real_RegCreateKeyExA)(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
static LSTATUS (WINAPI *real_RegQueryValueExA)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
static LSTATUS (WINAPI *real_RegSetValueExA)(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD);
static LSTATUS (WINAPI *real_RegDeleteKeyA)(HKEY, LPCSTR);
static LSTATUS (WINAPI *real_RegDeleteValueA)(HKEY, LPCSTR);
static LSTATUS (WINAPI *real_RegCloseKey)(HKEY);
static LSTATUS (WINAPI *real_RegEnumKeyExA)(HKEY, DWORD, LPSTR, LPDWORD, LPDWORD, LPSTR, LPDWORD, PFILETIME);

/* ---- keys in memory ---- */

static Key *find_key(const char *path)
{
    for (int i = 0; i < g_nkeys; i++)
        if (!lstrcmpiA(g_keys[i].path, path)) return &g_keys[i];
    return NULL;
}

/* a key exists if it was created or one of its subkeys was */
static BOOL key_exists(const char *path)
{
    int n = lstrlenA(path);
    for (int i = 0; i < g_nkeys; i++)
        if (!_strnicmp(g_keys[i].path, path, n) && (!g_keys[i].path[n] || g_keys[i].path[n] == '\\')) return TRUE;
    return FALSE;
}

static Key *add_key(const char *path)
{
    Key *k = find_key(path);
    if (k) return k;
    if (g_nkeys == g_capkeys) {
        g_capkeys = g_capkeys ? g_capkeys * 2 : 16;
        g_keys = realloc(g_keys, g_capkeys * sizeof *g_keys);
    }
    k = &g_keys[g_nkeys++];
    memset(k, 0, sizeof *k);
    lstrcpynA(k->path, path, sizeof k->path);
    return k;
}

static Value *find_value(Key *k, const char *name)
{
    for (int i = 0; k && i < k->count; i++)
        if (!lstrcmpiA(k->values[i].name, name)) return &k->values[i];
    return NULL;
}

static void set_value(Key *k, const char *name, DWORD type, const BYTE *data, DWORD size)
{
    Value *v = find_value(k, name);
    if (!v) {
        if (k->count == k->cap) {
            k->cap = k->cap ? k->cap * 2 : 8;
            k->values = realloc(k->values, k->cap * sizeof *k->values);
        }
        v = &k->values[k->count++];
        memset(v, 0, sizeof *v);
        lstrcpynA(v->name, name, sizeof v->name);
    }
    free(v->data);
    v->type = type;
    v->size = size;
    v->data = malloc(size ? size : 1);
    if (size) memcpy(v->data, data, size);
}

static void delete_value(Key *k, int i)
{
    free(k->values[i].data);
    k->values[i] = k->values[--k->count];
}

/* ---- registry.ini ---- */

/* [HKLM\Software\SmallRockets\Application\Squadron]
   Name=sz:text            (REG_SZ; \\ and \xHH for a backslash and control characters)
   Count=dword:00000001
   Data=hex:01ab           (any other type: hex(type):...)
   @ is the key's default value */

static void save(void)
{
    char tmp[MAX_PATH + 4];
    wsprintfA(tmp, "%s.tmp", g_file);
    FILE *f = fopen(tmp, "wb");
    if (!f) { log_line("registry: cannot write %s", tmp); return; }
    fputs("; Red Ace Squadron's registry keys, kept here by ddraw.dll in place of the Windows registry\r\n", f);
    for (int i = 0; i < g_nkeys; i++) {
        Key *k = &g_keys[i];
        fprintf(f, "\r\n[%s]\r\n", k->path);
        for (int j = 0; j < k->count; j++) {
            Value *v = &k->values[j];
            fprintf(f, "%s=", v->name[0] ? v->name : "@");
            if (v->type == REG_SZ || v->type == REG_EXPAND_SZ) {
                fputs(v->type == REG_SZ ? "sz:" : "expand:", f);
                for (DWORD n = 0; n < v->size && v->data[n]; n++) {
                    BYTE c = v->data[n];
                    if (c == '\\') fputs("\\\\", f);
                    else if (c < 0x20) fprintf(f, "\\x%02x", c);
                    else fputc(c, f);
                }
            } else if (v->type == REG_DWORD && v->size == 4) {
                fprintf(f, "dword:%08lx", *(DWORD *)v->data);
            } else {
                if (v->type == REG_BINARY) fputs("hex:", f);
                else fprintf(f, "hex(%lu):", v->type);
                for (DWORD n = 0; n < v->size; n++) fprintf(f, "%02x", v->data[n]);
            }
            fputs("\r\n", f);
        }
    }
    fclose(f);
    if (!MoveFileExA(tmp, g_file, MOVEFILE_REPLACE_EXISTING)) log_line("registry: cannot replace %s", g_file);
}

static int hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static void load(void)
{
    FILE *f = fopen(g_file, "rb");
    if (!f) return;
    char line[4096];
    Key *k = NULL;
    while (fgets(line, sizeof line, f)) {
        char *e = line + strlen(line);
        while (e > line && (e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
        if (line[0] == ';' || !line[0]) continue;
        if (line[0] == '[') {
            char *close = strrchr(line, ']');
            if (close) *close = 0;
            k = add_key(line + 1);
            continue;
        }
        char *eq = strchr(line, '='), *val, *colon;
        if (!k || !eq || !(colon = strchr(eq + 1, ':'))) continue;
        *eq = 0;
        *colon = 0;
        val = colon + 1;
        const char *name = strcmp(line, "@") ? line : "";
        const char *kind = eq + 1;
        static BYTE buf[4096];
        DWORD n = 0;
        if (!strcmp(kind, "sz") || !strcmp(kind, "expand")) {
            for (char *p = val; *p && n < sizeof buf - 1; p++) {
                if (p[0] == '\\' && p[1] == '\\') { buf[n++] = '\\'; p++; }
                else if (p[0] == '\\' && p[1] == 'x' && hexval(p[2]) >= 0 && hexval(p[3]) >= 0) {
                    buf[n++] = (BYTE)(hexval(p[2]) * 16 + hexval(p[3]));
                    p += 3;
                }
                else buf[n++] = *p;
            }
            buf[n++] = 0;
            set_value(k, name, strcmp(kind, "sz") ? REG_EXPAND_SZ : REG_SZ, buf, n);
        } else if (!strcmp(kind, "dword")) {
            DWORD d = strtoul(val, NULL, 16);
            set_value(k, name, REG_DWORD, (BYTE *)&d, 4);
        } else {
            DWORD type = REG_BINARY;
            if (!strncmp(kind, "hex(", 4)) type = strtoul(kind + 4, NULL, 10);
            for (char *p = val; hexval(p[0]) >= 0 && hexval(p[1]) >= 0 && n < sizeof buf; p += 2)
                buf[n++] = (BYTE)(hexval(p[0]) * 16 + hexval(p[1]));
            set_value(k, name, type, buf, n);
        }
    }
    fclose(f);
    log_line("registry: %d keys from %s", g_nkeys, g_file);
}

/* ---- handles ---- */

static char *fake_path(HKEY h)
{
    UINT_PTR v = (UINT_PTR)h - FAKE_BASE;
    if ((UINT_PTR)h < FAKE_BASE || v % 4 || v / 4 >= MAX_OPEN) return NULL;
    return g_open[v / 4];
}

static HKEY open_fake(const char *path)
{
    for (int i = 0; i < MAX_OPEN; i++)
        if (!g_open[i]) {
            g_open[i] = _strdup(path);
            return (HKEY)(UINT_PTR)(FAKE_BASE + 4 * i);
        }
    log_line("registry: too many open keys");
    return NULL;
}

/* Full path of root\sub if it is one of ours ("HKLM\Software\SmallRockets..."), else FALSE. */
static BOOL our_path(HKEY root, const char *sub, char *out, int size)
{
    const char *base = fake_path(root);
    if (!base) {
        if (root == HKEY_LOCAL_MACHINE) base = "HKLM";
        else if (root == HKEY_CURRENT_USER) base = "HKCU";
        else return FALSE;
    }
    while (sub && *sub == '\\') sub++;
    if (sub && *sub) _snprintf_s(out, size, _TRUNCATE, "%s\\%s", base, sub);
    else lstrcpynA(out, base, size);
    for (int n = lstrlenA(out); n > 0 && out[n - 1] == '\\'; ) out[--n] = 0;
    if (fake_path(root)) return TRUE;
    static const char prefix[] = "Software\\SmallRockets";
    const char *rest = out + 5;     /* after "HKLM\" */
    int n = sizeof prefix - 1;
    return lstrlenA(out) >= 5 + n && !_strnicmp(rest, prefix, n) && (!rest[n] || rest[n] == '\\');
}

/* ---- the hooks ---- */

static LSTATUS WINAPI my_RegOpenKeyExA(HKEY root, LPCSTR sub, DWORD opt, REGSAM sam, PHKEY out)
{
    char path[512];
    if (!our_path(root, sub, path, sizeof path)) return real_RegOpenKeyExA(root, sub, opt, sam, out);
    EnterCriticalSection(&g_lock);
    LSTATUS r = ERROR_FILE_NOT_FOUND;
    if (key_exists(path)) {
        *out = open_fake(path);
        r = *out ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
    }
    LeaveCriticalSection(&g_lock);
    log_debug("registry: open %s => %ld", path, r);
    return r;
}

static LSTATUS WINAPI my_RegCreateKeyExA(HKEY root, LPCSTR sub, DWORD res, LPSTR cls, DWORD opt, REGSAM sam,
                                        LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp)
{
    char path[512];
    if (!our_path(root, sub, path, sizeof path))
        return real_RegCreateKeyExA(root, sub, res, cls, opt, sam, sa, out, disp);
    EnterCriticalSection(&g_lock);
    BOOL existed = key_exists(path);
    if (!existed) {
        add_key(path);
        save();
    }
    if (disp) *disp = existed ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
    *out = open_fake(path);
    LeaveCriticalSection(&g_lock);
    log_debug("registry: create %s (%s)", path, existed ? "existed" : "new");
    return *out ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

static LSTATUS WINAPI my_RegQueryValueExA(HKEY h, LPCSTR name, LPDWORD res, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    const char *path = fake_path(h);
    if (!path) return real_RegQueryValueExA(h, name, res, type, data, cb);
    if (!name) name = "";
    EnterCriticalSection(&g_lock);
    Value *v = find_value(find_key(path), name);
    LSTATUS r = ERROR_FILE_NOT_FOUND;
    if (v) {
        if (type) *type = v->type;
        r = ERROR_SUCCESS;
        if (data && (!cb || *cb < v->size)) r = ERROR_MORE_DATA;
        else if (data) memcpy(data, v->data, v->size);
        if (cb) *cb = v->size;
    }
    LeaveCriticalSection(&g_lock);
    if (v &&(v->type == REG_SZ || v->type == REG_EXPAND_SZ))
        log_debug("registry: read %s\\%s => %ld \"%.80s\"", path, name, r, (char *)v->data);
    else
        log_debug("registry: read %s\\%s => %ld", path, name, r);
    return r;
}

static LSTATUS WINAPI my_RegSetValueExA(HKEY h, LPCSTR name, DWORD res, DWORD type, const BYTE *data, DWORD cb)
{
    const char *path = fake_path(h);
    if (!path) return real_RegSetValueExA(h, name, res, type, data, cb);
    if (!name) name = "";
    EnterCriticalSection(&g_lock);
    set_value(add_key(path), name, type, data, data ? cb : 0);
    save();
    LeaveCriticalSection(&g_lock);
    log_debug("registry: write %s\\%s (type %lu, %lu bytes)", path, name, type, cb);
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI my_RegDeleteValueA(HKEY h, LPCSTR name)
{
    const char *path = fake_path(h);
    if (!path) return real_RegDeleteValueA(h, name);
    if (!name) name = "";
    EnterCriticalSection(&g_lock);
    Key *k = find_key(path);
    LSTATUS r = ERROR_FILE_NOT_FOUND;
    for (int i = 0; k && i < k->count; i++)
        if (!lstrcmpiA(k->values[i].name, name)) {
            delete_value(k, i);
            save();
            r = ERROR_SUCCESS;
            break;
        }
    LeaveCriticalSection(&g_lock);
    log_debug("registry: delete %s\\%s => %ld", path, name, r);
    return r;
}

static LSTATUS WINAPI my_RegDeleteKeyA(HKEY root, LPCSTR sub)
{
    char path[512];
    if (!our_path(root, sub, path, sizeof path)) return real_RegDeleteKeyA(root, sub);
    EnterCriticalSection(&g_lock);
    int n = lstrlenA(path), removed = 0;
    for (int i = g_nkeys - 1; i >= 0; i--)
        if (!_strnicmp(g_keys[i].path, path, n) && (!g_keys[i].path[n] || g_keys[i].path[n] == '\\')) {
            while (g_keys[i].count) delete_value(&g_keys[i], 0);
            free(g_keys[i].values);
            g_keys[i] = g_keys[--g_nkeys];
            removed++;
        }
    if (removed) save();
    LeaveCriticalSection(&g_lock);
    log_debug("registry: delete key %s (%d keys)", path, removed);
    return removed ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}

static LSTATUS WINAPI my_RegEnumKeyExA(HKEY h, DWORD index, LPSTR name, LPDWORD cch, LPDWORD res, LPSTR cls,
                                      LPDWORD cchcls, PFILETIME ft)
{
    const char *path = fake_path(h);
    if (!path) return real_RegEnumKeyExA(h, index, name, cch, res, cls, cchcls, ft);
    EnterCriticalSection(&g_lock);
    /* the distinct names one level below path, in the order the keys were made */
    int n = lstrlenA(path);
    DWORD found = 0;
    LSTATUS r = ERROR_NO_MORE_ITEMS;
    for (int i = 0; i < g_nkeys; i++) {
        const char *p = g_keys[i].path;
        if (_strnicmp(p, path, n) || p[n] != '\\') continue;
        const char *child = p + n + 1, *end = strchr(child, '\\');
        int len = end ? (int)(end - child) : lstrlenA(child);
        BOOL seen = FALSE;
        for (int j = 0; j < i && !seen; j++) {
            const char *q = g_keys[j].path;
            seen = !_strnicmp(q, path, n) && q[n] == '\\' && !_strnicmp(q + n + 1, child, len) &&
                   (!q[n + 1 + len] || q[n + 1 + len] == '\\');
        }
        if (seen || found++ != index) continue;
        if ((DWORD)len >= *cch) r = ERROR_MORE_DATA;
        else {
            memcpy(name, child, len);
            name[len] = 0;
            *cch = len;
            if (cchcls) *cchcls = 0;
            if (ft) GetSystemTimeAsFileTime(ft);
            r = ERROR_SUCCESS;
        }
        break;
    }
    LeaveCriticalSection(&g_lock);
    log_debug("registry: enum %s #%lu => %ld %s", path, index, r, r ? "" : name);
    return r;
}

static LSTATUS WINAPI my_RegCloseKey(HKEY h)
{
    UINT_PTR v = (UINT_PTR)h - FAKE_BASE;
    if (!fake_path(h)) return real_RegCloseKey(h);
    EnterCriticalSection(&g_lock);
    free(g_open[v / 4]);
    g_open[v / 4] = NULL;
    LeaveCriticalSection(&g_lock);
    return ERROR_SUCCESS;
}

void registry_init(HMODULE game, const char *dir)
{
    InitializeCriticalSection(&g_lock);
    wsprintfA(g_file, "%s\\registry.ini", dir);
    load();
    hook_iat(game, "ADVAPI32.dll", "RegOpenKeyExA", my_RegOpenKeyExA, (void **)&real_RegOpenKeyExA);
    hook_iat(game, "ADVAPI32.dll", "RegCreateKeyExA", my_RegCreateKeyExA, (void **)&real_RegCreateKeyExA);
    hook_iat(game, "ADVAPI32.dll", "RegQueryValueExA", my_RegQueryValueExA, (void **)&real_RegQueryValueExA);
    hook_iat(game, "ADVAPI32.dll", "RegSetValueExA", my_RegSetValueExA, (void **)&real_RegSetValueExA);
    hook_iat(game, "ADVAPI32.dll", "RegDeleteKeyA", my_RegDeleteKeyA, (void **)&real_RegDeleteKeyA);
    hook_iat(game, "ADVAPI32.dll", "RegDeleteValueA", my_RegDeleteValueA, (void **)&real_RegDeleteValueA);
    hook_iat(game, "ADVAPI32.dll", "RegCloseKey", my_RegCloseKey, (void **)&real_RegCloseKey);
    hook_iat(game, "ADVAPI32.dll", "RegEnumKeyExA", my_RegEnumKeyExA, (void **)&real_RegEnumKeyExA);
}
