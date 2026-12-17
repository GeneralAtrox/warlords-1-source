#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include "launch_win32.h"
#include "game_board.h"
#include "scenario_import.h"

static char program_folder[MAX_PATH];

static int file_exists(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static int folder_exists(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static int join(char *out, size_t size, const char *folder, const char *name)
{
    int written = snprintf(out, size, "%s\\%s", folder, name);
    return written > 0 && (size_t)written < size;
}

static int is_dos_executable(const char *path)
{
    unsigned char hdr[64], sig[4];
    FILE *file;
    unsigned long pe_off;
    if (!file_exists(path)) return 0;
    file = fopen(path, "rb");
    if (!file) return 0;
    if (fread(hdr, 1, sizeof hdr, file) < 2 || hdr[0] != 'M' || hdr[1] != 'Z') {
        fclose(file);
        return 0;
    }
    pe_off = (unsigned long)hdr[60] | ((unsigned long)hdr[61] << 8) |
             ((unsigned long)hdr[62] << 16) | ((unsigned long)hdr[63] << 24);
    if (pe_off >= 64 && fseek(file, (long)pe_off, SEEK_SET) == 0 &&
        fread(sig, 1, 4, file) == 4 && memcmp(sig, "PE\0\0", 4) == 0) {
        fclose(file);
        return 0;
    }
    fclose(file);
    return 1;
}

/* The original program in a folder: retail first, then the demo. */
static int original_program(const char *folder, char *exe, size_t size)
{
    return (join(exe, size, folder, "WARLORDS.EXE") && is_dos_executable(exe)) ||
           (join(exe, size, folder, "WARDEMO.EXE") && is_dos_executable(exe));
}

static void find_program_folder(void)
{
    char *slash;
    DWORD length = GetModuleFileNameA(NULL, program_folder, MAX_PATH);
    if (!length || length >= MAX_PATH) strcpy(program_folder, ".");
    else if ((slash = strrchr(program_folder, '\\')) != NULL) *slash = 0;
}

static int choose_folder(char *folder)
{
    BROWSEINFOA info = {0};
    PIDLIST_ABSOLUTE chosen;
    int ok = 0;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    info.lpszTitle = "Choose the folder where Warlords is installed "
                     "(the one that holds WARLORDS.EXE).";
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    chosen = SHBrowseForFolderA(&info);
    if (chosen) {
        ok = SHGetPathFromIDListA(chosen, folder);
        CoTaskMemFree(chosen);
    }
    CoUninitialize();
    return ok;
}

static int contains_icase(const char *haystack, const char *needle)
{
    size_t nlen = strlen(needle);
    if (!nlen) return 1;
    for (; *haystack; ++haystack) {
        size_t i = 0;
        while (i < nlen && haystack[i]) {
            char a = haystack[i], b = needle[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != b) break;
            ++i;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

static int read_reg_string(HKEY root, const char *subkey, const char *value,
                           REGSAM view, char *out, DWORD size)
{
    HKEY key = NULL;
    DWORD type = 0, bytes = size;
    if (RegOpenKeyExA(root, subkey, 0, KEY_READ | view, &key) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExA(key, value, NULL, &type, (LPBYTE)out, &bytes) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || bytes == 0) {
        RegCloseKey(key);
        return 0;
    }
    out[bytes < size ? bytes : size - 1] = 0;
    RegCloseKey(key);
    return *out != 0;
}

static int try_steam_root(const char *steam_root, char *game, char *exe, size_t size)
{
    char cand[MAX_PATH], vdf_path[MAX_PATH], line[512];
    FILE *file;
    if (join(cand, sizeof cand, steam_root, "steamapps\\common\\Warlords") &&
        original_program(cand, exe, size)) {
        strcpy(game, cand);
        return 1;
    }
    if (!join(vdf_path, sizeof vdf_path, steam_root, "steamapps\\libraryfolders.vdf")) return 0;
    file = fopen(vdf_path, "r");
    if (!file) return 0;
    while (fgets(line, sizeof line, file)) {
        char *p = strstr(line, "\"path\"");
        char *q1, *q2, lib[MAX_PATH];
        size_t n = 0;
        if (!p) continue;
        q1 = strchr(p + 6, '"');
        if (!q1) continue;
        q2 = strchr(q1 + 1, '"');
        if (!q2) continue;
        for (char *c = q1 + 1; c < q2 && n + 1 < sizeof lib; ++c) {
            if (*c == '\\' && c + 1 < q2 && c[1] == '\\') ++c;
            lib[n++] = *c;
        }
        lib[n] = 0;
        if (join(cand, sizeof cand, lib, "steamapps\\common\\Warlords") &&
            original_program(cand, exe, size)) {
            fclose(file);
            strcpy(game, cand);
            return 1;
        }
    }
    fclose(file);
    return 0;
}

static int find_in_registry_tree(HKEY root, const char *base_key, const char *name_val,
                                 const char *path_val, char *game, char *exe, size_t size)
{
    static const REGSAM views[] = { KEY_WOW64_32KEY, KEY_WOW64_64KEY };
    for (unsigned v = 0; v < 2; ++v) {
        HKEY parent = NULL;
        DWORD idx = 0;
        if (RegOpenKeyExA(root, base_key, 0, KEY_READ | views[v], &parent) != ERROR_SUCCESS)
            continue;
        for (;; ++idx) {
            char sub[256], full[512], disp[256], loc[MAX_PATH];
            DWORD sub_len = sizeof sub;
            if (RegEnumKeyExA(parent, idx, sub, &sub_len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (snprintf(full, sizeof full, "%s\\%s", base_key, sub) <= 0) continue;
            if (name_val && read_reg_string(root, full, name_val, views[v], disp, sizeof disp) &&
                !contains_icase(disp, "warlords"))
                continue;
            if (read_reg_string(root, full, path_val, views[v], loc, sizeof loc) &&
                original_program(loc, exe, size)) {
                RegCloseKey(parent);
                strcpy(game, loc);
                return 1;
            }
        }
        RegCloseKey(parent);
    }
    return 0;
}

static int find_game(char *game, char *exe, size_t size, const char *settings)
{
    static const char *const usual[] = {
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Warlords",
        "C:\\Program Files\\Steam\\steamapps\\common\\Warlords",
        "C:\\Games\\GOG Galaxy\\Games\\Warlords", "C:\\GOG Games\\Warlords",
        "C:\\Program Files (x86)\\GOG Galaxy\\Games\\Warlords",
        "D:\\Games\\GOG Galaxy\\Games\\Warlords", "D:\\GOG Games\\Warlords"
    };
    char remembered[MAX_PATH], steam_root[MAX_PATH];
    strcpy(game, program_folder);
    if (original_program(game, exe, size)) return 1;
    GetPrivateProfileStringA("Warlords", "GameFolder", "", remembered, MAX_PATH, settings);
    if (*remembered && original_program(remembered, exe, size)) {
        strcpy(game, remembered);
        return 1;
    }
    if (read_reg_string(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath",
                        0, steam_root, sizeof steam_root) &&
        try_steam_root(steam_root, game, exe, size))
        return 1;
    if (read_reg_string(HKEY_LOCAL_MACHINE, "SOFTWARE\\Valve\\Steam", "InstallPath",
                        KEY_WOW64_32KEY, steam_root, sizeof steam_root) &&
        try_steam_root(steam_root, game, exe, size))
        return 1;
    if (find_in_registry_tree(HKEY_LOCAL_MACHINE, "SOFTWARE\\GOG.com\\Games",
                              "gameName", "path", game, exe, size) ||
        find_in_registry_tree(HKEY_CURRENT_USER, "SOFTWARE\\GOG.com\\Games",
                              "gameName", "path", game, exe, size) ||
        find_in_registry_tree(HKEY_LOCAL_MACHINE,
                              "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
                              "DisplayName", "InstallLocation", game, exe, size))
        return 1;
    for (unsigned i = 0; i < sizeof usual / sizeof usual[0]; ++i) {
        if (original_program(usual[i], exe, size)) {
            strcpy(game, usual[i]);
            return 1;
        }
    }
    for (;;) {
        if (!choose_folder(game)) return 0;
        if (original_program(game, exe, size)) return 1;
        if (MessageBoxA(NULL, "That folder does not hold WARLORDS.EXE or WARDEMO.EXE.\n"
                        "Choose the folder of your own Warlords installation.",
                        "Warlords", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
            return 0;
    }
}

void w1_open_launch_log(void)
{
    char log[MAX_PATH];
    if (!*program_folder) find_program_folder();
    if (join(log, sizeof log, program_folder, "warlords.log"))
        freopen(log, "w", stderr);
}

void w1_report_launch_failure(const char *summary)
{
    char text[1024], log[MAX_PATH];
    size_t used;
    FILE *file;
    fflush(stderr);
    if (w1_launch_switches.headless) {
        fprintf(stderr, "%s\n", summary);
        return;
    }
    snprintf(text, sizeof text, "%s\n\n", summary);
    used = strlen(text);
    if (join(log, sizeof log, program_folder, "warlords.log") && (file = fopen(log, "r")) != NULL) {
        used += fread(text + used, 1, sizeof text - used - 1, file);
        fclose(file);
    }
    text[used] = 0;
    MessageBoxA(NULL, text, "Warlords", MB_OK | MB_ICONERROR);
}

void w1_attach_parent_console(void)
{
    if (GetStdHandle(STD_ERROR_HANDLE) || !AttachConsole(ATTACH_PARENT_PROCESS)) return;
    freopen("CONOUT$", "w", stderr);
    if (!GetStdHandle(STD_OUTPUT_HANDLE)) freopen("CONOUT$", "w", stdout);
}

int w1_prepare_launch(char *tables, char *pictures, size_t size)
{
    char game[MAX_PATH], exe[MAX_PATH], settings[MAX_PATH], message[256];
    if (!*program_folder) find_program_folder();
    /* The original keeps its saved games in the current folder. */
    SetCurrentDirectoryA(program_folder);
    if (!join(settings, sizeof settings, program_folder, "warlords.ini") ||
        !find_game(game, exe, sizeof exe, settings))
        return 0;
    WritePrivateProfileStringA("Warlords", "GameFolder", game, settings);
    if (!join(tables, size, program_folder, "SCENARIO.DAT")) return 0;
    if (!(w1_launch_switches.headless && file_exists(tables))) {
        if (!w1_import_scenario(exe, tables, message, sizeof message)) {
            fprintf(stderr, "%s\n%s\n", exe, message);
            return 0;
        }
    }
    /* Retail keeps its pictures in PICTS; the demo keeps them beside its program. */
    if (!join(pictures, size, game, "PICTS") || !folder_exists(pictures))
        return join(pictures, size, game, ".");
    return 1;
}
