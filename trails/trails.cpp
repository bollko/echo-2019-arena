// EchoTrails: keeps the player trails attached when the game reuses a player body.
// The game attaches each trail once, when the player level loads. When a body goes back to the pool its use number
// goes up, the attachment turns invalid and the trail stays at the level origin. Each time a trail is switched on,
// this attaches it again with the two calls the game makes itself. Details: oldlook/trails/REPORT.md
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <share.h>
#include <string>
#include "../include/MinHook.h"

namespace {
uintptr_t base;
std::wstring dir;
constexpr uint64_t kTrail = 0xe92a9dad8fa4ddd1;
constexpr uintptr_t kSwitchOn = 0x44af80, kMakeHandle = 0xeeac0, kAttach = 0x627680;
std::atomic<int> seen{0}, repaired{0}, failed{0};

void logf(const char* fmt, ...) {
    FILE* f = _wfsopen((dir + L"\\EchoTrails.log").c_str(), L"a", _SH_DENYNO);
    if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

template <class T> T at(uintptr_t p) { return *reinterpret_cast<T*>(p); }

struct Handle {  // 0x50 bytes, empty state as the game sets it
    int64_t a = 0, b = -1, c = -1, d = -1;
    uint32_t use = 0xffffffff, e = 0;
    int64_t f = -1, g = -1, h = -1, i = 0;
    uint32_t j = 0xffff, k = 0;
};
static_assert(sizeof(Handle) == 0x50 && offsetof(Handle, use) == 0x20);

void repair(uintptr_t cs, uint32_t idx) {
    uintptr_t entry = at<uintptr_t>(cs + 0xf8) + 0x18 * at<uint16_t>(at<uintptr_t>(cs + 0xc8) + 4 * (idx & 0xffff));
    uintptr_t inst = at<uintptr_t>(entry + 0x10);
    if (!inst) return;
    uintptr_t row = at<uintptr_t>(at<uintptr_t>(cs + 0xb8)) + 0x98 * at<uint16_t>(entry);
    if (at<uint64_t>(row + 0x20) != kTrail || at<uint8_t>(inst + 0x324) != 3) return;
    if (++seen <= 4) logf("trail on (first few only)");
    uintptr_t model = at<uintptr_t>(at<uintptr_t>(cs + 0x80) + 0xc70);
    uint32_t old = at<uint32_t>(inst + 0x2f0), slot = old & 0xffff;
    if (!model || slot >= at<uint16_t>(model + 0xf8)) return;
    uint32_t now = slot | uint32_t(at<uint16_t>(at<uintptr_t>(model + 0xd0) + 4 * slot + 2)) << 16;
    if (now == old) return;
    Handle h;
    reinterpret_cast<void (*)(Handle*, uintptr_t, uint32_t)>(base + kMakeHandle)(&h, model, now);
    if (h.use != now) {  // the game refused: leave the trail as it was
        if (++failed <= 10) logf("body %u: could not re-attach (use %u to %u)", slot, old >> 16, now >> 16);
        return;
    }
    reinterpret_cast<void (*)(uintptr_t, Handle*, int32_t)>(base + kAttach)(inst, &h, at<int32_t>(inst + 0x320));
    int n = ++repaired;
    if (n <= 40 || n % 100 == 0) logf("body %u: trail re-attached (use %u to %u), total %d", slot, old >> 16, now >> 16, n);
}

void (*origOn)(uintptr_t, uint32_t);
void hookOn(uintptr_t cs, uint32_t idx) { repair(cs, idx); origOn(cs, idx); }
}  // namespace

// Also called by test.py with the address of its private copy of the game.
extern "C" __declspec(dllexport) int Install(uintptr_t gameBase) {
    base = gameBase;
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != 0x6452dff6) { logf("not echovr.exe build 631547; no hook"); return 0; }
    void* target = reinterpret_cast<void*>(base + kSwitchOn);
    // whole start of each function, so another build or another plugin's hook means "do nothing"
    if (memcmp(target, "\x48\x89\x5c\x24\x10\x56\x48\x83\xec\x20\x48\x8b\x81\xc8\x00\x00\x00", 17) ||
        memcmp(reinterpret_cast<void*>(base + kMakeHandle), "\x48\x89\x5c\x24\x10\x48\x89\x6c\x24\x18\x56\x57\x41\x56\x48\x83\xec\x40", 18) ||
        memcmp(reinterpret_cast<void*>(base + kAttach), "\xc6\x81\x24\x03\x00\x00\x03\x48\x8b\x02", 10)) {
        logf("unexpected game code; no hook"); return 0;
    }
    bool ok = MH_Initialize() == MH_OK && MH_CreateHook(target, reinterpret_cast<void*>(&hookOn), reinterpret_cast<void**>(&origOn)) == MH_OK && MH_EnableHook(target) == MH_OK;
    logf("EchoTrails 0.1.0: hook %s", ok ? "on" : "FAILED");
    return ok;
}
extern "C" __declspec(dllexport) int Repaired() { return repaired; }

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        dir = path;
        dir.resize(dir.find_last_of(L"\\/"));
        if (GetModuleHandleW(L"echovr.exe"))
            if (HANDLE t = CreateThread(nullptr, 0, [](LPVOID) -> DWORD { Install(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))); return 0; }, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
