// truekeys-cnf.dll in the mods folder of cnf-loader: starts an installed truekeys under CNF.
//
// Hosts normally map the game folder's amd_fidelityfx_loader_xbox.dll, which is how truekeys gets in.
// CNF answers that DLL's functions itself and never loads the file. This DLL is loaded before CNF runs,
// waits until CNF has mapped the game, and puts a jump on the game's entry point: the moment the host is
// done and no game code has run yet. There it loads the truekeys from the game folder, tells it where the
// game's image is, puts the entry point's bytes back and lets the game start. No file of CNF, the game or
// truekeys is changed.
//
// Written from the public PE / Win32 documentation and truekeys' source (GPL-3.0). GPL-3.0-or-later.
// Changed on 2027-01-01: a mod for a mods folder; it no longer takes the place of Windows' avrt.dll.
#include <windows.h>

#define BASE ((BYTE *)0x140000000ull)
#define STAMP 0x6AF783D4u
#define IMAGE 0x0B06D000u

// ---- log: truekeys-cnf.log beside this DLL ----------------------------------------------------
static HANDLE out = INVALID_HANDLE_VALUE;
static void put(const char *s) {
    DWORD w;
    if (out != INVALID_HANDLE_VALUE) WriteFile(out, s, (DWORD)lstrlenA(s), &w, NULL);
}
static void num(const char *label, ULONGLONG v) {
    char b[24]; int i = 0, d, on = 0;
    b[i++] = '0'; b[i++] = 'x';
    for (d = 60; d >= 0; d -= 4) {
        int x = (int)((v >> d) & 15);
        if (x || on || d == 0) { on = 1; b[i++] = (char)(x < 10 ? '0' + x : 'A' + x - 10); }
    }
    b[i] = 0;
    put(label); put(b);
}
static void putw(const char *label, const WCHAR *w) {
    static char b[2048];
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof b, NULL, NULL);
    put(label); put(n ? b : "?"); put("\r\n");
}

// ---- the game's file --------------------------------------------------------------------------
static WCHAR game[MAX_PATH * 4], keys[MAX_PATH * 4 + 64];
static BYTE entry_stock[14];
static DWORD entry_rva, text_rva, text_size, text_raw;

static BOOL at(HANDLE f, DWORD off, void *p, DWORD n) {
    DWORD got; LARGE_INTEGER o; o.QuadPart = off;
    return SetFilePointerEx(f, o, NULL, FILE_BEGIN) && ReadFile(f, p, n, &got, NULL) && got == n;
}
static BOOL same_tail(const WCHAR *s, int n, const WCHAR *tail) {
    int t = lstrlenW(tail);
    return n >= t && CompareStringOrdinal(s + n - t, t, tail, t, TRUE) == CSTR_EQUAL;
}
// The game's exe: the first argument that is an .exe after the host's own name.
static BOOL find_game(void) {
    const WCHAR *c = GetCommandLineW();
    int arg = 0;
    while (*c) {
        while (*c == ' ' || *c == '\t') c++;
        if (!*c) break;
        int n = 0, q = 0;
        for (; *c && (q || (*c != ' ' && *c != '\t')); c++) {
            if (*c == '"') { q = !q; continue; }
            if (n < MAX_PATH * 4 - 1) game[n++] = *c;
        }
        game[n] = 0;
        if (arg++ && same_tail(game, n, L".exe") && GetFileAttributesW(game) != INVALID_FILE_ATTRIBUTES) return TRUE;
    }
    // Started without one: what configure.cmd kept.
    WCHAR p[MAX_PATH + 32]; char raw[1024]; DWORD got = 0;
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", p, MAX_PATH);
    if (!n || n >= MAX_PATH) return FALSE;
    lstrcatW(p, L"\\cnf\\game.txt");
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    ReadFile(f, raw, sizeof raw - 1, &got, NULL); CloseHandle(f);
    while (got && (raw[got - 1] == '\r' || raw[got - 1] == '\n' || raw[got - 1] == ' ')) got--;
    raw[got] = 0;
    return MultiByteToWideChar(CP_OEMCP, 0, raw, -1, game, MAX_PATH * 4) && GetFileAttributesW(game) != INVALID_FILE_ATTRIBUTES;
}
static BOOL read_game(void) {
    BYTE h[0x1000]; BOOL ok = FALSE;
    HANDLE f = CreateFileW(game, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { put("the game's exe cannot be opened\r\n"); return FALSE; }
    if (at(f, 0, h, sizeof h) && *(WORD *)h == 0x5A4D && *(DWORD *)(h + 0x3C) < 0x800) {
        IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(h + *(DWORD *)(h + 0x3C));
        if (nt->FileHeader.TimeDateStamp != STAMP || nt->OptionalHeader.SizeOfImage != IMAGE)
            put("the game's exe is not build 1.0.2.1; truekeys stays off\r\n");
        else {
            IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
            entry_rva = nt->OptionalHeader.AddressOfEntryPoint;
            for (int i = 0; i < nt->FileHeader.NumberOfSections && (BYTE *)(s + 1) <= h + sizeof h; i++, s++)
                if (entry_rva >= s->VirtualAddress && entry_rva + 14 <= s->VirtualAddress + s->SizeOfRawData) {
                    text_rva = s->VirtualAddress; text_size = s->SizeOfRawData; text_raw = s->PointerToRawData;
                    if (s->Misc.VirtualSize < text_size) text_size = s->Misc.VirtualSize;
                    ok = at(f, text_raw + entry_rva - text_rva, entry_stock, 14);
                }
            if (!ok) put("the game's entry point was not found in its exe\r\n");
        }
    } else put("the game's exe cannot be read\r\n");
    CloseHandle(f);
    return ok;
}

// ---- start ------------------------------------------------------------------------------------
static HMODULE WINAPI gmh_w(const WCHAR *n) { return n ? GetModuleHandleW(n) : (HMODULE)BASE; }
static HMODULE WINAPI gmh_a(const char *n) { return n ? GetModuleHandleA(n) : (HMODULE)BASE; }
// truekeys' forwards to the original FidelityFX loader: CNF never calls them.
static UINT_PTR WINAPI unused(void) { put("a FidelityFX forward was called\r\n"); return 1; }

static BOOL starts(const char *s, const char *with) {
    for (; *with; s++, with++) if ((*s | 32) != (*with | 32)) return FALSE;
    return TRUE;
}
static BOOL bind_keys(BYTE *m) {
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(m + *(DWORD *)(m + 0x3C));
    IMAGE_DATA_DIRECTORY d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!d.VirtualAddress) return TRUE;
    for (IMAGE_IMPORT_DESCRIPTOR *i = (void *)(m + d.VirtualAddress); i->Name; i++) {
        const char *dll = (char *)m + i->Name;
        BOOL ffx = starts(dll, "amd_fidelityfx");
        HMODULE from = ffx ? NULL : LoadLibraryA(dll);
        ULONGLONG *name = (void *)(m + (i->OriginalFirstThunk ? i->OriginalFirstThunk : i->FirstThunk));
        ULONGLONG *slot = (void *)(m + i->FirstThunk);
        for (; *name; name++, slot++) {
            const char *fn = *name >> 63 ? (char *)(ULONG_PTR)(*name & 0xFFFF) : (char *)m + (DWORD)*name + 2;
            void *to = ffx ? (void *)unused : from ? (void *)GetProcAddress(from, fn) : NULL;
            if (!(*name >> 63) && !ffx) {
                if (!lstrcmpA(fn, "GetModuleHandleW")) to = (void *)gmh_w;
                if (!lstrcmpA(fn, "GetModuleHandleA")) to = (void *)gmh_a;
            }
            if (!to) { put("truekeys needs "); put(dll); put("!"); put(*name >> 63 ? "(ordinal)" : fn); put(", which is not there\r\n"); return FALSE; }
            DWORD old;
            if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) { put("truekeys' imports cannot be written\r\n"); return FALSE; }
            *(void **)slot = to;
            VirtualProtect(slot, 8, old, &old);
        }
    }
    return TRUE;
}
// Where CNF changed the game's code before truekeys came (to see what the two share).
static void changes(void) {
    static BYTE buf[0x10000];
    HANDLE f = CreateFileW(game, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD n = 0, shown = 0, from = 0, last = 0, tick = GetTickCount();
    LARGE_INTEGER o; o.QuadPart = text_raw; SetFilePointerEx(f, o, NULL, FILE_BEGIN);
    put("code changed by the host (from-to):");
    for (DWORD p = 0; p < text_size;) {
        DWORD want = text_size - p < sizeof buf ? text_size - p : sizeof buf, got = 0;
        if (!ReadFile(f, buf, want, &got, NULL) || !got) break;
        BYTE *mem = BASE + text_rva + p;
        for (DWORD k = 0; k < got; k++) {
            if (!(k & 7) && k + 8 <= got && *(ULONGLONG *)(buf + k) == *(ULONGLONG *)(mem + k)) { k += 7; continue; }
            if (buf[k] == mem[k]) continue;
            DWORD r = text_rva + p + k;
            if (from && r - last <= 16) { last = r; continue; }
            if (from && shown++ < 6000) { num(" ", from); num("-", last); }
            from = last = r; n++;
        }
        p += got;
    }
    if (from && shown < 6000) { num(" ", from); num("-", last); }
    num("\r\nplaces: ", n); num(", ms: ", GetTickCount() - tick); put("\r\n");
    CloseHandle(f);
}
static BOOL code(void *at_, const void *b, SIZE_T n) {
    DWORD old;
    if (!VirtualProtect(at_, n, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    for (SIZE_T i = 0; i < n; i++) ((volatile BYTE *)at_)[i] = ((const BYTE *)b)[i];
    VirtualProtect(at_, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at_, n);
    return TRUE;
}

__attribute__((used)) static ULONG_PTR entry_address;
static LONG ran;

// At the game's entry point, on the thread that starts the game.
__attribute__((used)) static void on_entry(void) {
    if (!code(BASE + entry_rva, entry_stock, 14)) put("the entry point could not be put back\r\n");
    if (InterlockedExchange(&ran, 1)) return;
    put("the game's entry point was reached\r\n");
    changes();
    BYTE *m = (BYTE *)LoadLibraryExW(keys, NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!m) { num("truekeys cannot be loaded, error ", GetLastError()); put("\r\n"); return; }
    num("truekeys mapped at ", (ULONG_PTR)m); put("\r\n");
    if (!GetProcAddress((HMODULE)m, "truekeys_dll_main")) { put("the DLL in the game folder is not truekeys: install truekeys there\r\n"); return; }
    if (!bind_keys(m)) return;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(BASE + *(DWORD *)(BASE + 0x3C));
    DWORD *size = &nt->OptionalHeader.SizeOfImage, had = *size, old;
    num("the game's header: size ", had); num(", stamp ", nt->FileHeader.TimeDateStamp); put("\r\n");
    BOOL swap = had != IMAGE && VirtualProtect(size, 4, PAGE_READWRITE, &old);
    if (swap) *size = IMAGE;
    IMAGE_NT_HEADERS64 *tk = (IMAGE_NT_HEADERS64 *)(m + *(DWORD *)(m + 0x3C));
    BOOL ok = ((BOOL (WINAPI *)(void *, DWORD, void *))(m + tk->OptionalHeader.AddressOfEntryPoint))(m, DLL_PROCESS_ATTACH, NULL);
    if (swap) { *size = had; VirtualProtect(size, 4, old, &old); }
    put(ok ? "truekeys started\r\n" : "truekeys' start returned FALSE\r\n");
}
__attribute__((naked, used)) static void trap(void) {
    __asm__(
        "push %rbp\n mov %rsp, %rbp\n"
        "push %rcx\n push %rdx\n push %r8\n push %r9\n push %rax\n push %r10\n push %r11\n push %rbx\n"
        "sub $0x80, %rsp\n and $-16, %rsp\n"
        "call on_entry\n"
        "lea -0x40(%rbp), %rsp\n"
        "pop %rbx\n pop %r11\n pop %r10\n pop %rax\n pop %r9\n pop %r8\n pop %rdx\n pop %rcx\n pop %rbp\n"
        "jmp *entry_address(%rip)\n");
}

// ---- waiting for the game ---------------------------------------------------------------------
typedef BOOL (WINAPI *protect_fn)(void *, SIZE_T, DWORD, DWORD *);
static protect_fn host_protect;
static LONG armed;

static BOOL readable(const void *p, SIZE_T n, BOOL *runs) {
    MEMORY_BASIC_INFORMATION i;
    if (!VirtualQuery(p, &i, sizeof i) || i.State != MEM_COMMIT || (i.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return FALSE;
    if (runs) *runs = (i.Protect & 0xF0) != 0;
    return (BYTE *)p + n <= (BYTE *)i.BaseAddress + i.RegionSize;
}
static void try_arm(void) {
    BOOL runs = FALSE;
    BYTE *e = BASE + entry_rva;
    if (armed || !readable(e, 14, &runs) || !runs || !readable(BASE, 0x400, NULL)) return;
    if (*(WORD *)BASE != 0x5A4D) return;
    for (int i = 0; i < 14; i++) if (e[i] != entry_stock[i]) return;
    if (InterlockedExchange(&armed, 1)) return;
    BYTE j[14] = {0xFF, 0x25, 0, 0, 0, 0};
    *(void **)(j + 6) = (void *)trap;
    entry_address = (ULONG_PTR)e;
    put(code(e, j, 14) ? "the game is mapped; waiting at its entry point\r\n" : "the game is mapped, but its entry point cannot be written\r\n");
}
static BOOL WINAPI on_protect(void *p, SIZE_T n, DWORD prot, DWORD *old) {
    BOOL r = host_protect(p, n, prot, old);
    if (!armed && r && (BYTE *)p < BASE + IMAGE && (BYTE *)p + n > BASE) {
        DWORD err = GetLastError();
        try_arm();
        SetLastError(err);
    }
    return r;
}
static BOOL hook_host(void) {
    BYTE *m = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(m + *(DWORD *)(m + 0x3C));
    DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    for (IMAGE_IMPORT_DESCRIPTOR *i = (void *)(m + rva); rva && i->Name; i++) {
        ULONGLONG *name = (void *)(m + i->OriginalFirstThunk);
        void **slot = (void *)(m + i->FirstThunk);
        for (; i->OriginalFirstThunk && *name; name++, slot++)
            if (!(*name >> 63) && !lstrcmpA((char *)m + (DWORD)*name + 2, "VirtualProtect")) {
                DWORD old;
                if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return FALSE;
                // Windows binds the imports of a program before it runs a DLL's start code.
                host_protect = (protect_fn)*slot;
                *slot = (void *)on_protect;
                VirtualProtect(slot, 8, old, &old);
                return TRUE;
            }
    }
    return FALSE;
}

BOOL WINAPI start(HINSTANCE self, DWORD why, void *r) {
    (void)r;
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    WCHAR p[MAX_PATH + 32], on[4];
    DWORD n = GetModuleFileNameW(self, p, MAX_PATH);
    if (!n || n >= MAX_PATH || GetEnvironmentVariableW(L"CNF_NO_TRUEKEYS", on, 4)) return TRUE;
    while (n && p[n - 1] != '\\') n--;
    lstrcpyW(p + n, L"truekeys-cnf.log");
    out = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    put("truekeys starter for CNF, 1.1.0\r\n");
    if (!find_game()) { put("the game's exe is not in the command line or game.txt\r\n"); return TRUE; }
    putw("game: ", game);
    lstrcpyW(keys, game);
    int k = lstrlenW(keys);
    while (k && keys[k - 1] != '\\' && keys[k - 1] != '/') k--;
    lstrcpyW(keys + k, L"amd_fidelityfx_loader_xbox_original.dll");
    if (GetFileAttributesW(keys) == INVALID_FILE_ATTRIBUTES) { put("truekeys is not installed in the game's folder\r\n"); return TRUE; }
    lstrcpyW(keys + k, L"amd_fidelityfx_loader_xbox.dll");
    if (!read_game()) return TRUE;
    put(hook_host() ? "waiting for the host to map the game\r\n" : "the host's VirtualProtect was not found\r\n");
    return TRUE;
}
