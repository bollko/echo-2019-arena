// EchoTrails: keeps the player trails attached when the game reuses a player body.
// The game attaches each trail once, when the player level loads. When a body goes back to the pool its use number
// goes up, the attachment turns invalid and the trail stays at the level origin. Each time a trail is switched on,
// this attaches it again with the two calls the game makes itself. Details: oldlook/trails/REPORT.md
// 0.2.0: also the 2019 boost effect. On boost the current player script still runs the 2019 steps: glow part of the booster on,
// 2 seconds, glow part off (states kOn, kTick, kOff). At those steps this switches the boost effect of the same player on and off
// and gives it the size it had in 2019. Without the boost rows in the player level nothing extra happens. oldlook/playerfx/boost
// 0.3.0: also the clock of the 2019 stun effect round the head. The current script only writes "stun intensity" 2 to the body, later the fall
// to 0. This puts the time since the stun into the lowest bits of that value, every frame, until the script ends the invulnerability.
// The value itself changes by less than 7 %, so every other material looks the same. The 2019 shells read the time. oldlook/chars/REPORT.md
// 0.4.0: logs the first 20 stun values with state, script, actor and what became of them, also when nothing matched, and the first call of the
// property node at all. The clock also starts when a state that is not known writes a full stun value.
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
constexpr uint64_t kTrail = 0xe92a9dad8fa4ddd1, kBlueFx = 0x2c9977b98b53050d, kOrangeFx = 0x2c9977b98b53050e;
constexpr uint64_t kBlue = 0x1aa0ca914ae2138f, kOrange = 0xe7883ffcf85d7dff;  // names of the rows, merge.py
constexpr uint64_t kGlow = 0x3c8332b1b8154e89, kInstanceModel = 0x96d91a362a75ad76, kParticleEffect = 0xb27851aa3111fc34;
constexpr float kStart = .4f;  // size at the start of a boost; also tells repair() that the plugin asked for it
constexpr uint32_t kOn = 0xb0930da0, kTick = 0xe64874bb, kOff = 0x4c29fbc5;  // states of player script acd35bdc14481483
constexpr uintptr_t kEnableNode = 0x1248cf0, kColorNode = 0x1297700, kActor = 0xc1e2d0, kSpace = 0x4f3700, kSystem = 0x105510, kEnable = 0x160070, kDisable = 0x9cb780;
constexpr uintptr_t kSwitchOn = 0x44af80, kMakeHandle = 0xeeac0, kAttach = 0x627680;
// stun: player script fa6d80c1532607cf
constexpr uint64_t kStunValue = 0x25f9811916f68a72;  // material property
constexpr uint64_t kStunScript = 0xfa6d80c1532607cf;
constexpr uint32_t kStunStart = 0xb644f061, kStunAgain = 0xbee2bf7e, kStunHide = 0x28ba36ba, kStunEnd = 0x260e3fe0, kStunEnd2 = 0x51ad2857, kStunFall = 0x5776a1d3, kStunWait = 0x9c9a6b92;  // its states; the last one waits, every frame
constexpr uintptr_t kPropertyNode = 0x129b200, kCameraValue = 0xda28e0;
std::atomic<int> seen{0}, repaired{0}, failed{0}, boosts{0}, stuns{0}, stunValues{0}, nodeCalls{0};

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
    uint64_t fx = at<uint64_t>(row + 0x20);
    if ((fx != kTrail && fx != kBlueFx && fx != kOrangeFx) || at<uint8_t>(inst + 0x324) != 3) return;
    // A player who left during a boost leaves the effect switched on for the next user of the body: keep it at size 0 until that one boosts.
    if (fx != kTrail && at<float>(inst + 0x344) != kStart) memset(reinterpret_cast<void*>(inst + 0x344), 0, 12);
    if (fx == kTrail && ++seen <= 4) logf("trail on (first few only)");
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
    if (n <= 40 || n % 100 == 0) logf("body %u: effect re-attached (use %u to %u), total %d", slot, old >> 16, now >> 16, n);
}

void (*origOn)(uintptr_t, uint32_t);
void hookOn(uintptr_t cs, uint32_t idx) { repair(cs, idx); origOn(cs, idx); }

// The boost effect `name` of the player that runs this script thread, found the way the game's own node finds a component.
bool find(uintptr_t thread, uint64_t name, uintptr_t& cs, uint32_t& idx) {
    uintptr_t script = at<uintptr_t>(thread), vars = at<uintptr_t>(script + 0x68);
    uint64_t self[3];
    memcpy(self, reinterpret_cast<void*>(vars + 0xd8), sizeof self);
    if (!reinterpret_cast<int (*)(uintptr_t, uint64_t*)>(base + kActor)(thread, self)) return false;
    uintptr_t space = at<uintptr_t>(at<uintptr_t>(at<uintptr_t>(script + 0x30)) + 0x80);
    if (self[0] != ~0ull) space = reinterpret_cast<uintptr_t (*)(uintptr_t, uint64_t)>(base + kSpace)(space, self[0]);
    if (!space || !(cs = reinterpret_cast<uintptr_t (*)(uintptr_t, uint64_t)>(base + kSystem)(space, kParticleEffect))) return false;
    idx = 0xffff;
    at<void* (*)(uintptr_t, uint32_t*, uint64_t, uint64_t)>(at<uintptr_t>(cs) + 0x1a8)(cs, &idx, self[1], name);
    return (idx & 0xffff) != 0xffff;
}

// Size of the effect in 2019: (frame at 30 per second, size), eased between the points. y was gone earlier than x and z.
float size(float frame, bool y) {
    static const float k[][2] = {{0, kStart}, {2, 1.4f}, {20, 1.2f}, {30, 1}, {32, .6f}, {36, .8f}, {38, .6f}, {60, 0}};
    for (int i = 1; i < 8; ++i) {
        float end = y && i == 7 ? 46.f : k[i][0];
        if (frame >= end) continue;
        float u = (frame - k[i - 1][0]) / (end - k[i - 1][0]);
        if (u < 0) u = 0;
        return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * u * u * (3 - 2 * u);
    }
    return 0;
}

void boost(uintptr_t thread, uint32_t state) {
    uintptr_t script = at<uintptr_t>(thread), cs;
    uint32_t idx;
    const float* team = reinterpret_cast<float*>(at<uintptr_t>(script + 0x68) + 0xbc);  // trail colour; white = no team = the blue one, as in 2019
    uint64_t mine = team[0] > team[2] ? kOrange : kBlue;
    if (state == kOff) {  // both, in case the team changed
        for (uint64_t name : {kBlue, kOrange})
            if (find(thread, name, cs, idx)) reinterpret_cast<void (*)(uintptr_t, uint32_t, uint32_t)>(base + kDisable)(cs, idx, 1);
        return;
    }
    if (!find(thread, mine, cs, idx)) return;
    uintptr_t inst = at<uintptr_t>(at<uintptr_t>(cs + 0xf8) + 0x18 * at<uint16_t>(at<uintptr_t>(cs + 0xc8) + 4 * (idx & 0xffff)) + 0x10);
    if (!inst) return;
    float frame = state == kOn ? 0 : (at<int64_t>(script + 0x58) - at<int64_t>(thread + 0x28)) * 30e-6f;
    float* scale = reinterpret_cast<float*>(inst + 0x344);
    scale[0] = scale[2] = size(frame, false);
    scale[1] = size(frame, true);
    if (state != kOn) return;
    reinterpret_cast<void (*)(uintptr_t, uint32_t, uint32_t)>(base + kEnable)(cs, idx, 1);
    int n = ++boosts;
    if (n <= 20 || n % 100 == 0) logf("boost: %s effect on, total %d", mine == kOrange ? "orange" : "blue", n);
}

// Both nodes get (pointer to the script thread, arguments). Only the player script names kGlow.
void (*origEnable)(uintptr_t*, uintptr_t);
void hookEnable(uintptr_t* ctx, uintptr_t args) {
    uint32_t state = at<uint32_t>(*ctx + 0x10);
    if (at<uint64_t>(args + 0x20) == kGlow && at<uint64_t>(args + 0x18) == kInstanceModel && (state == kOn || state == kOff)) boost(*ctx, state);
    origEnable(ctx, args);
}
int (*origColor)(uintptr_t*, uintptr_t);
int hookColor(uintptr_t* ctx, uintptr_t args) {
    if (at<uint64_t>(args + 0x18) == kGlow && at<uint32_t>(*ctx + 0x10) == kTick) boost(*ctx, kTick);
    return origColor(ctx, args);
}

// Time since the stun in the low 19 bits of the value: 9 bits mark, 10 bits time in 1/128 s. chars/build.py reads it.
float stamp(float value, float seconds) {
    uint32_t bits, ticks = seconds < 0 ? 0 : seconds >= 1023 / 128.f ? 1023 : uint32_t(seconds * 128);
    if (value < 1e-6f) value = 1e-6f;  // the effect goes on after the glow has gone
    memcpy(&bits, &value, 4);
    bits = (bits & ~0x7ffffu) | 0x155u << 10 | ticks;
    memcpy(&value, &bits, 4);
    return value;
}
struct Stun { uintptr_t script; int64_t start; float value; uint8_t args[0x50]; } stunned[64];
SRWLOCK stunLock = SRWLOCK_INIT;
Stun* current(uintptr_t script, int64_t now) {  // call with stunLock held
    for (Stun& s : stunned)
        if (s.script == script) {
            if (now >= s.start && now - s.start < 8000000) return &s;
            s.script = 0;
        }
    return nullptr;
}
int (*origProperty)(uintptr_t*, uintptr_t);
// Proof for the log. The first 0x78 bytes of a script instance are in use by the scripts themselves, so reading them is safe.
void logStun(uintptr_t thread, uintptr_t args, const char* what) {
    int n = ++stunValues;
    if (n > 20) return;
    uintptr_t script = at<uintptr_t>(thread);
    int where = -1;
    for (int o = 0; o < 0x78; o += 8) if (at<uint64_t>(script + o) == kStunScript) where = o;
    logf("stun value %d: %.3f type %u, state %08x, script %p%s, actor %016llx %016llx, model %016llx, time %.2f s: %s", n, at<float>(args + 0x34), at<uint32_t>(args + 0x30),
         at<uint32_t>(thread + 0x10), reinterpret_cast<void*>(script), where < 0 ? "" : " (fa6d80c1532607cf)", at<unsigned long long>(args), at<unsigned long long>(args + 8),
         at<unsigned long long>(args + 0x18), at<int64_t>(script + 0x58) * 1e-6, what);
}
int hookProperty(uintptr_t* ctx, uintptr_t args) {
    if (nodeCalls.load(std::memory_order_relaxed) == 0 && nodeCalls++ == 0) logf("property node runs: first property %016llx, state %08x", at<unsigned long long>(args + 0x28), at<uint32_t>(*ctx + 0x10));
    if (at<uint64_t>(args + 0x28) != kStunValue) return origProperty(ctx, args);
    if (at<uint32_t>(args + 0x30) != 0) { logStun(*ctx, args, "not a number, left alone"); return origProperty(ctx, args); }
    uintptr_t script = at<uintptr_t>(*ctx);
    uint32_t state = at<uint32_t>(*ctx + 0x10);
    int64_t now = at<int64_t>(script + 0x58);
    float value = at<float>(args + 0x34);
    uint8_t copy[0x50];
    AcquireSRWLockExclusive(&stunLock);
    Stun* s = current(script, now);
    bool known = state == kStunAgain || state == kStunHide || state == kStunEnd || state == kStunEnd2 || state == kStunFall;
    bool starts = state == kStunStart || (!s && !known && value > 1.5f);
    if (starts) {
        for (Stun& f : stunned)
            if (!s && !f.script) s = &f;
        if (s) { s->script = script; s->start = now; s->value = value; memcpy(s->args, reinterpret_cast<void*>(args), sizeof s->args); }
    } else if (s && (state == kStunEnd || state == kStunEnd2)) {
        s->script = 0;
        s = nullptr;
    } else if (state == kStunHide) {  // the spectator looks out of this player's eyes: really 0
        s = nullptr;
    } else if (s && state != kStunAgain) {
        s->value = value;  // the fall after the stun
    }
    float out = s ? stamp(s->value, (now - s->start) * 1e-6f) : value;
    bool mine = s != nullptr;
    ReleaseSRWLockExclusive(&stunLock);
    logStun(*ctx, args, !mine ? "no clock" : starts ? "clock starts" : "clock runs");
    if (!mine) return origProperty(ctx, args);
    if (starts) { int n = ++stuns; if (n <= 20 || n % 100 == 0) logf("stun: clock on, total %d", n); }
    memcpy(copy, reinterpret_cast<void*>(args), sizeof copy);
    memcpy(copy + 0x34, &out, 4);
    return origProperty(ctx, reinterpret_cast<uintptr_t>(copy));
}
// The script asks for the spectator camera in every frame between the stun and the end of the invulnerability (its variable at 0xb0 is 1 then).
uintptr_t (*origCamera)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
uintptr_t hookCamera(uintptr_t thread, uintptr_t out, uintptr_t c, uintptr_t d) {
    if (at<uint32_t>(thread + 0x10) == kStunWait) {
        uintptr_t script = at<uintptr_t>(thread);
        uint8_t copy[0x50];
        bool mine = false;
        int64_t now = at<int64_t>(script + 0x58);
        AcquireSRWLockExclusive(&stunLock);
        if (Stun* s = current(script, now); s && at<uint8_t>(at<uintptr_t>(script + 0x68) + 0xb0) == 1) {
            float value = stamp(s->value, (now - s->start) * 1e-6f);
            memcpy(copy, s->args, sizeof copy);
            memcpy(copy + 0x34, &value, 4);
            mine = true;
        }
        ReleaseSRWLockExclusive(&stunLock);
        if (mine) origProperty(&thread, reinterpret_cast<uintptr_t>(copy));
    }
    return origCamera(thread, out, c, d);
}
template <size_t N> bool same(uintptr_t rva, const char (&code)[N]) { return !memcmp(reinterpret_cast<void*>(base + rva), code, N - 1); }
// For functions that are only called: another DLL may have hooked them (evr-runtime.dll does), then a jump replaces the first 5 bytes. Calling through its hook is what the game does too.
template <size_t N> bool callable(uintptr_t rva, const char (&code)[N]) { return same(rva, code) || (at<uint8_t>(base + rva) == 0xe9 && !memcmp(reinterpret_cast<void*>(base + rva + 5), code + 5, N - 6)); }
}  // namespace

// Also called by test.py with the address of its private copy of the game. 0 = nothing hooked, 1 = trails, 2 = trails and boost; + 4 = stun clock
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
    logf("EchoTrails 0.4.0: trail hook %s", ok ? "on" : "FAILED");
    if (!ok) return 0;
    int stun = 0;
    if (!same(kPropertyNode, "\x48\x89\x4c\x24\x08\x55\x53\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57\x48\x8d\xac\x24\x28\xfb\xff\xff\x48\x81\xec\xd8\x05\x00\x00") ||
        !same(kCameraValue, "\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x18\x57\x48\x83\xec\x20\x48\x8b\xfa\x48\x8b\xf1\x48\x85\xd2")) {
        logf("unexpected game code; no stun clock");
    } else {
        void *p = reinterpret_cast<void*>(base + kPropertyNode), *c = reinterpret_cast<void*>(base + kCameraValue);
        bool on = MH_CreateHook(p, reinterpret_cast<void*>(&hookProperty), reinterpret_cast<void**>(&origProperty)) == MH_OK &&
                  MH_CreateHook(c, reinterpret_cast<void*>(&hookCamera), reinterpret_cast<void**>(&origCamera)) == MH_OK && MH_EnableHook(p) == MH_OK && MH_EnableHook(c) == MH_OK;
        if (!on) { MH_DisableHook(c); MH_DisableHook(p); }
        logf("stun clock %s", on ? "on" : "FAILED");
        stun = on ? 4 : 0;
    }
    if (!same(kEnableNode, "\x40\x55\x56\x48\x81\xec\x58\x04\x00\x00\x0f\x10\x02\x48\x8b\xea") ||
        !same(kColorNode, "\x48\x89\x5c\x24\x08\x55\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57\x48\x8d\xac\x24\x70\xfb\xff\xff\x48\x81\xec\x90\x05\x00\x00") ||
        !callable(kActor, "\x40\x53\x48\x83\xec\x30\x48\x8b\xda\x4c\x8b\xd1\x48\x8b\x12\xb8\xff\xff\x00\x00") ||
        !callable(kSpace, "\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x20\x48\x8b\x79\x08\x48\x8b\xda\x48\x8b\xcf") ||
        !callable(kSystem, "\x48\x89\x5c\x24\x10\x57\x48\x83\xec\x20\x48\x8b\xda\x48\x8b\xf9\x48\x8b\x91\x50") ||
        !callable(kEnable, "\x48\x89\x5c\x24\x20\x55\x56\x41\x56\x48\x83\xec\x40\x48\x8b\xb1\x80\x00\x00\x00") ||
        !callable(kDisable, "\x48\x83\xec\x78\x48\x8b\xc1\x66\x44\x89\x44\x24\x20")) {
        logf("unexpected game code; no boost effect");
        return 1 + stun;
    }
    void *a = reinterpret_cast<void*>(base + kEnableNode), *b = reinterpret_cast<void*>(base + kColorNode);
    bool both = MH_CreateHook(a, reinterpret_cast<void*>(&hookEnable), reinterpret_cast<void**>(&origEnable)) == MH_OK &&
                MH_CreateHook(b, reinterpret_cast<void*>(&hookColor), reinterpret_cast<void**>(&origColor)) == MH_OK && MH_EnableHook(b) == MH_OK && MH_EnableHook(a) == MH_OK;
    if (!both) { MH_DisableHook(a); MH_DisableHook(b); }
    logf("boost hooks %s", both ? "on" : "FAILED");
    return (both ? 2 : 1) + stun;
}
extern "C" __declspec(dllexport) int Repaired() { return repaired; }
extern "C" __declspec(dllexport) int Boosts() { return boosts; }
extern "C" __declspec(dllexport) int Stuns() { return stuns; }
extern "C" __declspec(dllexport) int StunValues() { return stunValues; }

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
