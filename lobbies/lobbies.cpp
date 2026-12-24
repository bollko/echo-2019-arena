// EchoLobbies: the Kronos lobby and the official Christmas lobby in one install.
// The manifest holds the stock lobby under its own names (Christmas builds on it) and our versions under names of their
// own; EchoLobbies.txt lists them (written by oldlook/oldlook.py). When the game looks an asset up, this answers with ours:
//   always  assets evr-runtime's EchoCombat pack would put back to stock
//   kronos  lobby parts, unless the map loader has the Christmas lobby on for this load
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <share.h>
#include <string>
#include <utility>
#include "../include/MinHook.h"

namespace {
std::wstring dir, bin;
constexpr uintptr_t kLookup = 0xfa1fe0;
constexpr uint64_t kLobby = 0xd09afd15b1c75c04;
constexpr size_t kOut = 0x470;  // the lookup's result; +0x418 frame, +0x438 offset in it
using Key = std::pair<uint64_t, uint64_t>;
struct Ours { uint64_t name; bool kronos; };
std::map<Key, Ours> table;
std::map<uint64_t, uint64_t> probes;  // type -> second name of the stock lobby's own row
std::atomic<int> christmas{-1}, served{0}, missed{0};

void logf(const char* fmt, ...) {
    // not next to the DLL: the launcher overwrites that folder when Echo closes
    FILE* f = _wfsopen((bin + L"\\plugin_logs\\EchoLobbies.log").c_str(), L"a", _SH_DENYNO);
    if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

using Lookup = uint32_t (*)(void*, uint64_t type, uint64_t name, void*, void*, void*, void*, uint8_t* out);
Lookup orig;  // the map loader's hook, then the game

// The map loader answers for the lobby's own names while the Christmas lobby is on: then the lobby's row is no longer
// at the same place as its second name, which the loader does not know.
void look(void* m, void* s, void* a, void* b, void* c) {
    int now = 0;
    for (auto& [type, twin] : probes) {
        alignas(16) uint8_t x[kOut], y[kOut];
        if (orig(m, type, kLobby, s, a, b, c, x) || orig(m, type, twin, s, a, b, c, y)) continue;
        if (memcmp(x + 0x418, y + 0x418, 8) || memcmp(x + 0x438, y + 0x438, 8)) now = 1;
    }
    if (christmas.exchange(now) != now) logf("lobby: %s", now ? "Christmas" : "Kronos");
}

uint32_t hook(void* m, uint64_t type, uint64_t name, void* s, void* a, void* b, void* c, uint8_t* out) {
    auto it = table.find({type, name});
    if (it == table.end()) return orig(m, type, name, s, a, b, c, out);
    if (it->second.kronos) {
        if (name == kLobby || christmas < 0) look(m, s, a, b, c);  // the lobby's two wings follow the lobby
        if (christmas == 1) return orig(m, type, name, s, a, b, c, out);
    }
    if (orig(m, type, it->second.name, s, a, b, c, out) == 0) { ++served; return 0; }
    if (++missed <= 5) logf("%016llx %016llx: our copy is not in the manifest", type, name);
    return orig(m, type, name, s, a, b, c, out);
}

bool readTable() {
    FILE* f = _wfsopen((dir + L"\\EchoLobbies.txt").c_str(), L"r", _SH_DENYNO);
    if (!f) return false;
    char line[200], when[16];
    unsigned long long t, n, o;
    while (fgets(line, sizeof line, f))
        if (sscanf_s(line, "%llx %llx %llx %15s", &t, &n, &o, when, (unsigned)sizeof when) == 4) {
            if (!strcmp(when, "probe")) probes[t] = o;
            else table[{t, n}] = {o, !strcmp(when, "kronos")};
        }
    fclose(f);
    return !table.empty();
}

// Christmas=0: the runtime's own "not this lobby map" note, which its log says to delete to undo. Ours only.
void setChristmas() {
    std::wstring note = bin + L"\\plugins\\echomaps\\gpu-guard.json";
    bool on = GetPrivateProfileIntW(L"EchoLobbies", L"Christmas", 1, (dir + L"\\EchoLobbies.ini").c_str()) != 0;
    char have[1024] = {};
    if (FILE* f = _wfsopen(note.c_str(), L"rb", _SH_DENYNO)) { fread(have, 1, sizeof have - 1, f); fclose(f); }
    if (have[0] && !strstr(have, "EchoLobbies")) { logf("Christmas is off: the runtime turned it off for this graphics card"); return; }
    if (on) { if (have[0]) DeleteFileW(note.c_str()); return; }
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW((bin + L"\\plugins\\echomaps\\maps\\mpl_lobby_b2.kfclvl").c_str(), GetFileExInfoStandard, &a)) return;
    if (FILE* f = _wfsopen(note.c_str(), L"wb", _SH_DENYNO)) {
        fprintf(f, "{\"christmas_off_for\": \"%llu %llu fix 5\", \"reason\": \"EchoLobbies.ini Christmas=0\"}\n",
                (unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow,
                (unsigned long long)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime);
        fclose(f);
        logf("Christmas is off in EchoLobbies.ini");
    }
}
}  // namespace

// Also called by test.py with the address of its private copy of the game.
extern "C" __declspec(dllexport) int Install(uintptr_t base, void* target) {
    if (!readTable()) { logf("no EchoLobbies.txt; no hook"); return 0; }
    if (!target) {
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        if (nt->FileHeader.TimeDateStamp != 0x6452dff6) { logf("not echovr.exe build 631547; no hook"); return 0; }
        target = reinterpret_cast<void*>(base + kLookup);
        // stock start, or the map loader's jump in its place (it must hook first: it refuses changed code)
        if (*static_cast<uint8_t*>(target) != 0xe9 && memcmp(target, "\x48\x89\x5c\x24\x08\x4c\x89\x44\x24\x18\x48\x89\x54\x24\x10\x56\x57\x41\x56", 19)) {
            logf("unexpected game code; no hook"); return 0;
        }
        setChristmas();
    }
    bool loader = *static_cast<uint8_t*>(target) == 0xe9;
    MH_STATUS i = MH_Initialize();
    bool ok = (i == MH_OK || i == MH_ERROR_ALREADY_INITIALIZED) && MH_CreateHook(target, reinterpret_cast<void*>(&hook), reinterpret_cast<void**>(&orig)) == MH_OK && MH_EnableHook(target) == MH_OK;
    logf("EchoLobbies 0.1.0: hook %s, %zu assets, map loader %s", ok ? "on" : "FAILED", table.size(), loader ? "found" : "not there");
    return ok;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        dir = path; dir.resize(dir.find_last_of(L"\\/"));
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        bin = path; bin.resize(bin.find_last_of(L"\\/"));
        if (GetModuleHandleW(L"echovr.exe"))
            if (HANDLE t = CreateThread(nullptr, 0, [](LPVOID) -> DWORD { Install(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)), nullptr); return 0; }, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
