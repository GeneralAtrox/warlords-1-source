#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include "launch_win32.h"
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

static int find_game(char *game, char *exe, size_t size, const char *settings)
{
    static const char *const usual[] = {
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Warlords",
        "C:\\Games\\GOG Galaxy\\Games\\Warlords", "C:\\GOG Games\\Warlords",
        "C:\\Program Files (x86)\\GOG Galaxy\\Games\\Warlords"
    };
    char remembered[MAX_PATH];
    strcpy(game, program_folder);
    if (original_program(game, exe, size)) return 1;
    GetPrivateProfileStringA("Warlords", "GameFolder", "", remembered, MAX_PATH, settings);
    if (*remembered && original_program(remembered, exe, size)) {
        strcpy(game, remembered);
        return 1;
    }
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
    if (!w1_import_scenario(exe, tables, message, sizeof message)) {
        fprintf(stderr, "%s\n%s\n", exe, message);
        return 0;
    }
    /* Retail keeps its pictures in PICTS; the demo keeps them beside its program. */
    if (!join(pictures, size, game, "PICTS") || !folder_exists(pictures))
        return join(pictures, size, game, ".");
    return 1;
}
