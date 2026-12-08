// Fog Control — 1.0
//
// Version-universal F4SE fog control for Fallout 4 OG / NG / AE.
// Bethesda resolves fog first; this plugin then transforms only the nine proven
// resolved Sky fog scalars. Fog Distance preserves Bethesda's authored Near-Far span
// proportionally, while Fog Start and Fog End provide additive endpoint adjustment. The
// resolver hook performs no VirtualQuery calls; OG/NG live qualification uses bounded
// read probes before the plugin is permitted to modify fog state.

// Minimal runtime views used by Fog Control.
// Fog source and environment type are deliberately separate: Bethesda may run the Sky/WTHR
// resolver while the player is inside an interior CELL.  The active profile is therefore selected
// from PlayerCharacter::parentCell->cellFlags, not Sky::mode or the resolver identity.

using u8  = unsigned char;
using u16 = unsigned short;
using u32 = unsigned int;
using u64 = unsigned long long;
using s32 = int;

struct TESFileArrayView {
    void** data;
    u32 size;
    u32 pad;
};

struct TESFileContainerView {
    TESFileArrayView* array;
};

struct TESFormView {
    void* vtbl;                         // 00
    TESFileContainerView sourceFiles;   // 08
    u32 formFlags;                      // 10
    u32 formID;                         // 14
    u16 inGameFormFlags;                // 18
    u8 formType;                        // 1A
    u8 pad1B[5];                        // 1B
};
static_assert(sizeof(TESFormView) == 0x20, "TESForm view mismatch");

struct TESObjectCELLView {
    u8 pad000[0x14];
    u32 formID;                         // 14
    u8 pad018[0x40 - 0x18];
    u16 cellFlags;                      // 40; bit 0 = interior
};
static_assert(__builtin_offsetof(TESObjectCELLView, formID) == 0x14, "TESObjectCELL formID offset mismatch");
static_assert(__builtin_offsetof(TESObjectCELLView, cellFlags) == 0x40, "TESObjectCELL cellFlags offset mismatch");

struct PlayerCharacterView {
    u8 pad000[0xB8];
    TESObjectCELLView* parentCell;      // 0B8 (TESObjectREFR::parentCell)
};
static_assert(__builtin_offsetof(PlayerCharacterView, parentCell) == 0xB8, "PlayerCharacter parentCell offset mismatch");

static constexpr u16 kCellFlagIsInterior = 1u << 0;
static constexpr u16 kCellFlagShowSky = 1u << 7;
static constexpr u16 kCellFlagUseSkyLighting = 1u << 8;

struct TESWeatherView {
    TESFormView form;                   // 000
    u8 pad020[0xA6C - 0x20];
    u8 weatherData[20];                 // A6C (flags are weatherData[11])
    float fogData[18];                  // A80
};
static_assert(__builtin_offsetof(TESWeatherView, weatherData) == 0xA6C, "TESWeather weatherData offset mismatch");
static_assert(__builtin_offsetof(TESWeatherView, fogData) == 0xA80, "TESWeather fogData offset mismatch");

struct SkyView {
    u8 pad000[0x28];
    void* extLightingOverride;          // 028
    u32 currentRoom;                    // 030
    u32 previousRoom;                   // 034
    float lightingTransition;           // 038
    float lightingTransitionTimer;      // 03C
    void* currentClimate;               // 040
    TESWeatherView* currentWeather;     // 048
    TESWeatherView* lastWeather;        // 050
    TESWeatherView* defaultWeather;     // 058
    TESWeatherView* overrideWeather;    // 060
    u8 pad068[0x2D0 - 0x68];
    float prevFogDistances[8];          // 2D0
    float prevFogHeight;                // 2F0 (not owned by the two proven scalar resolvers)
    float prevFogPower;                 // 2F4
    float prevFogClamp;                 // 2F8
    float prevFogHighDensityScale;      // 2FC
    u8 pad300[0x328 - 0x300];
    float fogDistances[8];              // 328: [0] Near [1] Far [2] WaterNear [3] WaterFar [4-7] vertical fog scalars
    float fogHeight;                    // 348 (not refreshed by the two proven scalar resolvers)
    float fogPower;                     // 34C
    float fogClamp;                     // 350 (WTHR/LGTM Max/Clamp)
    float fogHighDensityScale;          // 354
    float currentGameHour;              // 358
    float lastWeatherUpdate;            // 35C
    float currentWeatherPct;            // 360
    float lastWindDirection;            // 364
    float lastWindDirectionRange;       // 368
    u32 mode;                            // 36C: 0 None, 1 Interior, 2 SkyDomeOnly, 3 Full
    u8 pad370[0x394 - 0x370];
    u32 flags;                           // 394
};
static_assert(__builtin_offsetof(SkyView, currentWeather) == 0x48, "Sky currentWeather offset mismatch");
static_assert(__builtin_offsetof(SkyView, lightingTransition) == 0x38, "Sky lightingTransition offset mismatch");
static_assert(__builtin_offsetof(SkyView, fogDistances) == 0x328, "Sky fogDistances offset mismatch");
static_assert(__builtin_offsetof(SkyView, fogPower) == 0x34C, "Sky fogPower offset mismatch");
static_assert(__builtin_offsetof(SkyView, currentWeatherPct) == 0x360, "Sky transition offset mismatch");
static_assert(__builtin_offsetof(SkyView, mode) == 0x36C, "Sky mode offset mismatch");

// The nine scalar fog values proven to be written by both Bethesda's WTHR resolver (2208850)
// and interior CELL/LGTM resolver path (2208866 -> 2208874).
struct FogState {
    float nearDistance;
    float farDistance;
    float heightMid;
    float heightRange;
    float farHeightMid;
    float farHeightRange;
    float power;
    float clamp;
    float highDensityScale;
};

static inline FogState ReadFogState(const SkyView* sky) {
    FogState s{};
    if (!sky) return s;
    s.nearDistance       = sky->fogDistances[0];
    s.farDistance        = sky->fogDistances[1];
    s.heightMid          = sky->fogDistances[4];
    s.heightRange        = sky->fogDistances[5];
    s.farHeightMid       = sky->fogDistances[6];
    s.farHeightRange     = sky->fogDistances[7];
    s.power              = sky->fogPower;
    s.clamp              = sky->fogClamp;
    s.highDensityScale   = sky->fogHighDensityScale;
    return s;
}

static inline void WriteFogState(SkyView* sky, const FogState& s) {
    if (!sky) return;
    sky->fogDistances[0] = s.nearDistance;
    sky->fogDistances[1] = s.farDistance;
    sky->fogDistances[4] = s.heightMid;
    sky->fogDistances[5] = s.heightRange;
    sky->fogDistances[6] = s.farHeightMid;
    sky->fogDistances[7] = s.farHeightRange;
    sky->fogPower = s.power;
    sky->fogClamp = s.clamp;
    sky->fogHighDensityScale = s.highDensityScale;
}


using s64 = long long;
using SIZE_T = unsigned long long;
using DWORD = unsigned long;
using HANDLE = void*;
using HMODULE = void*;
using BOOL = int;

#define WINAPI __stdcall
#define TRUE 1
#define PAGE_EXECUTE_READWRITE 0x40u
#define PAGE_EXECUTE_READ 0x20u
#define PAGE_EXECUTE 0x10u
#define PAGE_READWRITE 0x04u
#define PAGE_READONLY 0x02u
#define PAGE_GUARD 0x100u
#define PAGE_NOACCESS 0x01u
#define MEM_COMMIT 0x1000u
#define GENERIC_WRITE 0x40000000u
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 0x00000001u
#define FILE_SHARE_WRITE 0x00000002u
#define CREATE_ALWAYS 2u
#define OPEN_EXISTING 3u
#define FILE_ATTRIBUTE_NORMAL 0x00000080u
#define INVALID_HANDLE_VALUE ((HANDLE)(-1LL))
#define CSIDL_PERSONAL 0x0005
#define CSIDL_FLAG_CREATE 0x8000
#define SHGFP_TYPE_CURRENT 0u

extern "C" {
__declspec(dllimport) HMODULE WINAPI GetModuleHandleA(const char* name);
__declspec(dllimport) DWORD WINAPI GetModuleFileNameA(HMODULE module, char* path, DWORD size);
__declspec(dllimport) BOOL WINAPI VirtualProtect(void* address, SIZE_T size, DWORD newProtect, DWORD* oldProtect);
__declspec(dllimport) SIZE_T WINAPI VirtualQuery(const void* address, void* buffer, SIZE_T length);
__declspec(dllimport) BOOL WINAPI ReadProcessMemory(HANDLE process, const void* base, void* buffer, SIZE_T size, SIZE_T* bytesRead);
__declspec(dllimport) BOOL WINAPI FlushInstructionCache(HANDLE process, const void* address, SIZE_T size);
__declspec(dllimport) HANDLE WINAPI GetCurrentProcess(void);
__declspec(dllimport) HANDLE WINAPI CreateFileA(const char* name, DWORD access, DWORD share, void* sec, DWORD creation, DWORD flags, HANDLE templ);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE file, void* data, DWORD bytes, DWORD* read, void* overlapped);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE file, const void* data, DWORD bytes, DWORD* written, void* overlapped);
__declspec(dllimport) BOOL WINAPI FlushFileBuffers(HANDLE file);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE h);
__declspec(dllimport) BOOL WINAPI CreateDirectoryA(const char* path, void* security);
__declspec(dllimport) DWORD WINAPI GetPrivateProfileStringA(const char* section, const char* key, const char* defaultValue, char* returned, DWORD size, const char* fileName);
__declspec(dllimport) HANDLE WINAPI FindFirstChangeNotificationA(const char* path, BOOL watchSubtree, DWORD notifyFilter);
__declspec(dllimport) BOOL WINAPI FindNextChangeNotification(HANDLE handle);
__declspec(dllimport) BOOL WINAPI FindCloseChangeNotification(HANDLE handle);
__declspec(dllimport) DWORD WINAPI WaitForSingleObject(HANDLE handle, DWORD milliseconds);
__declspec(dllimport) void WINAPI Sleep(DWORD milliseconds);
using ThreadProc = DWORD (WINAPI*)(void*);
__declspec(dllimport) HANDLE WINAPI CreateThread(void* attributes, SIZE_T stackSize, ThreadProc startAddress, void* parameter, DWORD creationFlags, DWORD* threadId);
__declspec(dllimport) s32 WINAPI SHGetFolderPathA(void* hwnd, s32 csidl, void* token, DWORD flags, char* path);
}

extern "C" int _fltused = 0;
extern "C" void* memcpy(void* dst, const void* src, SIZE_T n) {
    u8* d = static_cast<u8*>(dst);
    const u8* s = static_cast<const u8*>(src);
    for (SIZE_T i = 0; i < n; ++i) d[i] = s[i];
    return dst;
}
extern "C" void* memset(void* dst, int c, SIZE_T n) {
    u8* d = static_cast<u8*>(dst);
    for (SIZE_T i = 0; i < n; ++i) d[i] = static_cast<u8>(c);
    return dst;
}
extern "C" long _InterlockedCompareExchange(volatile long* destination, long exchange, long comparand);
extern "C" long _InterlockedExchange(volatile long* target, long value);
extern "C" long _InterlockedIncrement(volatile long* addend);
extern "C" long long _InterlockedCompareExchange64(volatile long long* destination, long long exchange, long long comparand);
extern "C" long long _InterlockedExchange64(volatile long long* target, long long value);
extern "C" long long _InterlockedIncrement64(volatile long long* addend);
#pragma intrinsic(_InterlockedCompareExchange)
#pragma intrinsic(_InterlockedExchange)
#pragma intrinsic(_InterlockedIncrement)
#pragma intrinsic(_InterlockedCompareExchange64)
#pragma intrinsic(_InterlockedExchange64)
#pragma intrinsic(_InterlockedIncrement64)

struct F4SEInterface {
    u32 f4seVersion;
    u32 runtimeVersion;
    u32 editorVersion;
    u32 isEditor;
    void* (*QueryInterface)(u32 id);
    u32 (*GetPluginHandle)(void);
    u32 (*GetReleaseIndex)(void);
    const void* (*GetPluginInfo)(const char* name);
    const char* (*GetSaveFolderName)(void);
};

struct F4SETrampolineInterface {
    u32 interfaceVersion;
    void* (*AllocateFromBranchPool)(u32 plugin, SIZE_T size);
    void* (*AllocateFromLocalPool)(u32 plugin, SIZE_T size);
};

struct PluginInfo {
    u32 infoVersion;
    const char* name;
    u32 version;
};

struct F4SEPluginVersionData {
    u32 dataVersion;
    u32 pluginVersion;
    char name[256];
    char author[256];
    u32 addressIndependence;
    u32 structureIndependence;
    u32 compatibleVersions[16];
    u32 seVersionRequired;
    u32 reservedNonBreaking;
    u32 reservedBreaking;
    u8 reserved[512];
};

static constexpr u32 kPluginVersion = 100u;
static constexpr u32 kAddressIndependence = (1u << 1) | (1u << 2);
static constexpr u32 kStructureIndependence = (1u << 1) | (1u << 2);

extern "C" __declspec(dllexport) F4SEPluginVersionData F4SEPlugin_Version = {
    1,
    kPluginVersion,
    "FogControl",
    "MinisterWody",
    kAddressIndependence,
    kStructureIndependence,
    {0},
    0, 0, 0, {0}
};

struct MemoryBasicInformation {
    void* baseAddress;
    void* allocationBase;
    u32 allocationProtect;
    u16 partitionId;
    u16 pad16;
    SIZE_T regionSize;
    u32 state;
    u32 protect;
    u32 type;
    u32 pad2C;
};
static_assert(sizeof(MemoryBasicInformation) == 0x30, "MEMORY_BASIC_INFORMATION x64 layout mismatch");

struct RuntimeVersionParts { u32 major; u32 minor; u32 patch; u32 build; };
static RuntimeVersionParts DecodeRuntimeVersion(u32 packed) {
    return {(packed >> 24) & 0xFFu, (packed >> 16) & 0xFFu, (packed >> 4) & 0x0FFFu, packed & 0x0Fu};
}

enum RuntimeFamily : u8 { kFamilyUnsupported = 0, kFamilyOG = 1, kFamilyNG = 2, kFamilyAE = 3 };

struct RuntimeProfile {
    RuntimeFamily family;
    const char* name;
    u64 fogResolverId;
    u64 playerSingletonId;
    u64 updateColorsId;
    u64 setColorId;
    u64 setWeatherId;
};

static const RuntimeProfile kOGProfile = { kFamilyOG, "OG", 153929ULL, 412034ULL, 1037177ULL, 1447162ULL, 1244028ULL };
static const RuntimeProfile kNGProfile = { kFamilyNG, "NG", 2208850ULL, 2690919ULL, 2208849ULL, 2208855ULL, 2208859ULL };
static const RuntimeProfile kAEProfile = { kFamilyAE, "AE", 2208850ULL, 4798212ULL, 2208849ULL, 2208855ULL, 2208859ULL };

static const RuntimeProfile* SelectRuntimeProfile(u32 packed) {
    const RuntimeVersionParts v = DecodeRuntimeVersion(packed);
    if (v.major == 1u && v.minor == 11u) return &kAEProfile;
    if (v.major == 1u && v.minor == 10u) return v.patch >= 980u ? &kNGProfile : &kOGProfile;
    return nullptr;
}

static constexpr u32 kEntryPatchLength = 6u;
static constexpr u8 kSharedResolverPrefix6[6] = { 0x40,0x53,0x48,0x83,0xEC,0x70 };
static constexpr u8 kExpectedUnwindHeader8[8] = { 0x01,0x06,0x02,0x00,0x06,0xD2,0x02,0x30 };
static constexpr u8 kAEExteriorFogResolverPrefix32[32] = {
    0x40,0x53,0x48,0x83,0xEC,0x70,0x48,0x83,
    0x79,0x48,0x00,0x48,0x8B,0xD9,0x0F,0x29,
    0x74,0x24,0x60,0x0F,0x29,0x7C,0x24,0x50,
    0x44,0x0F,0x29,0x54,0x24,0x20,0x0F,0x84
};

struct AddressMapping { u64 id; u64 offset; };
static_assert(sizeof(AddressMapping) == 16, "AddressMapping layout mismatch");

using FogResolverFn = void (*)(SkyView* sky);

static HANDLE g_log = INVALID_HANDLE_VALUE;
static HANDLE g_process = nullptr;
static u8* g_gameBase = nullptr;
static u8* g_skyFogResolver = nullptr;
static PlayerCharacterView** g_playerSingleton = nullptr;
static FogResolverFn g_originalSkyFogResolver = nullptr;
static void* g_branchBlock = nullptr;
static u32 g_runtimeVersion = 0;
static const RuntimeProfile* g_runtimeProfile = nullptr;
static volatile long g_settingsWatcherStarted = 0;
static volatile long g_debugLogLevel = 1;
static volatile long g_liveQualified = 0;
static volatile long g_liveQualificationLogged = 0;
static bool g_skyHookInstalled = false;

// Settings are published with a tiny seqlock. The watcher writes off the gameplay path;
// the fog resolver copies a consistent immutable snapshot without locks or file I/O.
struct FogProfileSettings {
    float nearOffset;
    float farOffset;
    float fogLengthMultiplier;
    float heightMidOffset;
    float heightRangeMultiplier;
    float farHeightMidOffset;
    float farHeightRangeMultiplier;
    float fogBuildup;
    float fogCapEffect;
    float heightDensityEffect;
};

struct FogSettings {
    bool enabled;
    bool exteriorEnabled;
    bool interiorEnabled;
    u8 weatherClassMask;
    u8 skyLitInteriorPolicy;  // 0 Bypass, 1 Exterior Profile, 2 Interior Profile
    u8 debugLogLevel;         // 0 Off, 1 Errors/startup/qualification, 2 Verbose settings
    u8 reserved;
    FogProfileSettings exterior;
    FogProfileSettings interior;
};

static volatile long g_settingsSequence = 0;
static FogSettings g_publishedSettings{};

enum EnvironmentKind : u8 {
    kEnvironmentUnknown = 0,
    kEnvironmentExterior = 1,
    kEnvironmentInterior = 2
};

enum ProfileKind : u8 {
    kProfileNone = 0,
    kProfileExterior = 1,
    kProfileInterior = 2
};

struct EnvironmentState {
    EnvironmentKind kind;
    u32 cellFormID;
    u16 cellFlags;
    bool skyLitInterior;
};


static SIZE_T StrLen(const char* s) {
    SIZE_T n = 0;
    if (!s) return 0;
    while (s[n]) ++n;
    return n;
}

static void AppendChar(char* out, SIZE_T cap, SIZE_T& pos, char c) {
    if (!out || pos + 1 >= cap) return;
    out[pos++] = c;
    out[pos] = 0;
}

static void AppendText(char* out, SIZE_T cap, SIZE_T& pos, const char* text) {
    if (!out || !text || cap < 2) return;
    while (*text && pos + 1 < cap) out[pos++] = *text++;
    out[pos] = 0;
}

static void AppendU64(char* out, SIZE_T cap, SIZE_T& pos, u64 value) {
    char tmp[32];
    u32 count = 0;
    do {
        tmp[count++] = static_cast<char>('0' + (value % 10ULL));
        value /= 10ULL;
    } while (value && count < sizeof(tmp));
    while (count) AppendChar(out, cap, pos, tmp[--count]);
}

static void AppendHex(char* out, SIZE_T cap, SIZE_T& pos, u64 value, u32 digits) {
    static const char kHex[] = "0123456789ABCDEF";
    AppendText(out, cap, pos, "0x");
    for (s32 i = static_cast<s32>(digits) - 1; i >= 0; --i) {
        AppendChar(out, cap, pos, kHex[(value >> (static_cast<u32>(i) * 4u)) & 0xFu]);
    }
}

static u32 FloatBits(float value) {
    u32 bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static void AppendFloat3(char* out, SIZE_T cap, SIZE_T& pos, float value) {
    const u32 bits = FloatBits(value);
    const u32 exponent = (bits >> 23) & 0xFFu;
    if (exponent == 0xFFu) {
        AppendText(out, cap, pos, (bits & 0x7FFFFFu) ? "nan" : ((bits >> 31) ? "-inf" : "inf"));
        return;
    }
    if (value > 9000000000000.0f || value < -9000000000000.0f) {
        AppendText(out, cap, pos, "bits=");
        AppendHex(out, cap, pos, bits, 8);
        return;
    }

    const bool neg = value < 0.0f;
    float absValue = neg ? -value : value;
    u64 scaled = static_cast<u64>(absValue * 1000.0f + 0.5f);
    const u64 whole = scaled / 1000ULL;
    u32 frac = static_cast<u32>(scaled % 1000ULL);
    if (neg) AppendChar(out, cap, pos, '-');
    AppendU64(out, cap, pos, whole);
    AppendChar(out, cap, pos, '.');
    AppendChar(out, cap, pos, static_cast<char>('0' + ((frac / 100u) % 10u)));
    AppendChar(out, cap, pos, static_cast<char>('0' + ((frac / 10u) % 10u)));
    AppendChar(out, cap, pos, static_cast<char>('0' + (frac % 10u)));
}

static void LogRaw(const char* text) {
    if (_InterlockedCompareExchange(&g_debugLogLevel, 0, 0) <= 0) return;
    if (g_log == INVALID_HANDLE_VALUE || !text) return;
    const SIZE_T length = StrLen(text);
    SIZE_T offset = 0;
    while (offset < length) {
        const DWORD wanted = static_cast<DWORD>((length - offset) > 0x7FFFFFFFULL ? 0x7FFFFFFF : (length - offset));
        DWORD written = 0;
        if (!WriteFile(g_log, text + offset, wanted, &written, nullptr) || written == 0) break;
        offset += written;
    }
}

static void LogLine(const char* text) {
    LogRaw(text);
    LogRaw("\r\n");
}

static bool BuildGameDirectoryFilePath(const char* relativePath, char* outPath, u32 capacity) {
    if (!relativePath || !outPath || capacity < 8) return false;
    const DWORD length = GetModuleFileNameA(nullptr, outPath, capacity);
    if (!length || length >= capacity) return false;
    u32 cut = length;
    while (cut > 0 && outPath[cut - 1] != '\\' && outPath[cut - 1] != '/') --cut;
    u32 i = 0;
    while (relativePath[i] && cut + i + 1 < capacity) {
        outPath[cut + i] = relativePath[i];
        ++i;
    }
    if (relativePath[i]) return false;
    outPath[cut + i] = 0;
    return true;
}

static bool AppendUInt32Decimal(char* out, u32 capacity, u32& pos, u32 value) {
    char tmp[16];
    u32 count = 0;
    do {
        tmp[count++] = static_cast<char>('0' + (value % 10u));
        value /= 10u;
    } while (value && count < sizeof(tmp));
    if (pos + count + 1 > capacity) return false;
    while (count) out[pos++] = tmp[--count];
    out[pos] = 0;
    return true;
}

static bool AppendPathText(char* out, u32 capacity, u32& pos, const char* text) {
    if (!out || !text) return false;
    while (*text) {
        if (pos + 1 >= capacity) return false;
        out[pos++] = *text++;
    }
    out[pos] = 0;
    return true;
}

static bool BuildAddressLibraryRelativePath(u32 runtime, char* out, u32 capacity) {
    if (!out || capacity < 64) return false;
    const RuntimeVersionParts v = DecodeRuntimeVersion(runtime);
    u32 p = 0;
    out[0] = 0;
    return AppendPathText(out, capacity, p, "Data\\F4SE\\Plugins\\version-") &&
           AppendUInt32Decimal(out, capacity, p, v.major) &&
           AppendPathText(out, capacity, p, "-") &&
           AppendUInt32Decimal(out, capacity, p, v.minor) &&
           AppendPathText(out, capacity, p, "-") &&
           AppendUInt32Decimal(out, capacity, p, v.patch) &&
           AppendPathText(out, capacity, p, "-") &&
           AppendUInt32Decimal(out, capacity, p, v.build) &&
           AppendPathText(out, capacity, p, ".bin");
}

static bool AppendPathComponent(char* path, u32 capacity, const char* component) {
    if (!path || !component || capacity < 4) return false;
    u32 length = 0;
    while (length < capacity && path[length]) ++length;
    if (length == 0 || length >= capacity) return false;
    if (path[length - 1] != '\\' && path[length - 1] != '/') {
        if (length + 1 >= capacity) return false;
        path[length++] = '\\';
    }
    u32 i = 0;
    while (component[i] && length + i + 1 < capacity) {
        path[length + i] = component[i];
        ++i;
    }
    if (component[i]) return false;
    path[length + i] = 0;
    return true;
}

static bool BuildF4SELogPath(char* path, u32 capacity) {
    if (!path || capacity < 64) return false;
    if (SHGetFolderPathA(nullptr, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, path) < 0 || !path[0]) return false;
    if (!AppendPathComponent(path, capacity, "My Games")) return false;
    CreateDirectoryA(path, nullptr);
    if (!AppendPathComponent(path, capacity, "Fallout4")) return false;
    CreateDirectoryA(path, nullptr);
    if (!AppendPathComponent(path, capacity, "F4SE")) return false;
    CreateDirectoryA(path, nullptr);
    return AppendPathComponent(path, capacity, "FogControl.log");
}


static bool TextEquals(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (*a != *b) return false;
        ++a; ++b;
    }
    return *a == 0 && *b == 0;
}

static bool ParseBoolText(const char* text, bool fallback) {
    if (!text || !text[0]) return fallback;
    if ((text[0] == '1' && text[1] == 0) || TextEquals(text, "true") || TextEquals(text, "True") || TextEquals(text, "TRUE")) return true;
    if ((text[0] == '0' && text[1] == 0) || TextEquals(text, "false") || TextEquals(text, "False") || TextEquals(text, "FALSE")) return false;
    return fallback;
}

static bool ParseIntText(const char* text, s32* out) {
    if (!text || !out) return false;
    const char* p = text;
    while (*p == ' ' || *p == '\t') ++p;
    bool negative = false;
    if (*p == '+' || *p == '-') {
        negative = (*p == '-');
        ++p;
    }
    bool any = false;
    s64 value = 0;
    while (*p >= '0' && *p <= '9') {
        any = true;
        value = value * 10 + static_cast<s64>(*p - '0');
        if (value > 2147483648LL) return false;
        ++p;
    }
    while (*p == ' ' || *p == '\t') ++p;
    if (!any || *p != 0) return false;
    if (negative) value = -value;
    if (value < -2147483648LL || value > 2147483647LL) return false;
    *out = static_cast<s32>(value);
    return true;
}

static s32 ReadIniInt(const char* file, const char* section, const char* key, s32 fallback, s32 minimum, s32 maximum) {
    static const char* kMissing = "{FOGCONTROL_MISSING_91F4}";
    char value[96]{};
    GetPrivateProfileStringA(section, key, kMissing, value, static_cast<DWORD>(sizeof(value)), file);
    if (TextEquals(value, kMissing)) return fallback;
    s32 parsed = fallback;
    if (!ParseIntText(value, &parsed)) return fallback;
    if (parsed < minimum) parsed = minimum;
    if (parsed > maximum) parsed = maximum;
    return parsed;
}

static bool ParseFloatText(const char* text, float* out) {
    if (!text || !out) return false;
    const char* p = text;
    while (*p == ' ' || *p == '\t') ++p;
    bool negative = false;
    if (*p == '+' || *p == '-') {
        negative = (*p == '-');
        ++p;
    }
    bool any = false;
    double value = 0.0;
    while (*p >= '0' && *p <= '9') {
        any = true;
        value = value * 10.0 + static_cast<double>(*p - '0');
        ++p;
    }
    if (*p == '.') {
        ++p;
        double scale = 0.1;
        while (*p >= '0' && *p <= '9') {
            any = true;
            value += static_cast<double>(*p - '0') * scale;
            scale *= 0.1;
            ++p;
        }
    }
    while (*p == ' ' || *p == '\t') ++p;
    if (!any || *p != 0) return false;
    if (negative) value = -value;
    if (value < -1000000.0 || value > 1000000.0) return false;
    *out = static_cast<float>(value);
    return true;
}

static bool ReadIniBool(const char* file, const char* section, const char* key, bool fallback) {
    static const char* kMissing = "{FOGCONTROL_MISSING_91F4}";
    char value[96]{};
    GetPrivateProfileStringA(section, key, kMissing, value, static_cast<DWORD>(sizeof(value)), file);
    if (TextEquals(value, kMissing)) return fallback;
    return ParseBoolText(value, fallback);
}

static float ReadIniFloat(const char* file, const char* section, const char* key, float fallback, float minimum, float maximum) {
    static const char* kMissing = "{FOGCONTROL_MISSING_91F4}";
    char value[96]{};
    GetPrivateProfileStringA(section, key, kMissing, value, static_cast<DWORD>(sizeof(value)), file);
    if (TextEquals(value, kMissing)) return fallback;
    float parsed = fallback;
    if (!ParseFloatText(value, &parsed)) return fallback;
    if (parsed < minimum) parsed = minimum;
    if (parsed > maximum) parsed = maximum;
    return parsed;
}

static FogProfileSettings NeutralProfile() {
    FogProfileSettings p{};
    p.nearOffset = 0.0f;
    p.farOffset = 0.0f;
    p.fogLengthMultiplier = 1.0f;
    p.heightMidOffset = 0.0f;
    p.heightRangeMultiplier = 1.0f;
    p.farHeightMidOffset = 0.0f;
    p.farHeightRangeMultiplier = 1.0f;
    p.fogBuildup = 0.0f;
    p.fogCapEffect = 1.0f;
    p.heightDensityEffect = 1.0f;
    return p;
}

static FogSettings DefaultSettings() {
    FogSettings s{};
    s.enabled = true;
    s.exteriorEnabled = true;
    s.interiorEnabled = true;
    s.weatherClassMask = 0x01u; // Pleasant only by default; all transforms are neutral.
    s.skyLitInteriorPolicy = 2u; // Interior Profile; preserves 0.6 behavior.
    s.debugLogLevel = 1u;        // Errors-level operational diagnostics by default.
    s.reserved = 0u;
    s.exterior = NeutralProfile();
    s.interior = NeutralProfile();
    return s;
}

static void ReadProfile(FogProfileSettings* p, const char* file, const char* section) {
    if (!p || !file || !section) return;
    p->nearOffset               = ReadIniFloat(file, section, "fNearOffset", p->nearOffset, -500000.0f, 500000.0f);
    p->farOffset                = ReadIniFloat(file, section, "fFarOffset", p->farOffset, -500000.0f, 500000.0f);
    // Relative Fog Distance remains the validated span transform; Fog End is applied afterward.
    p->fogLengthMultiplier      = ReadIniFloat(file, section, "fFogLengthMultiplier", p->fogLengthMultiplier, 0.10f, 4.0f);
    p->heightMidOffset          = ReadIniFloat(file, section, "fHeightMidOffset", p->heightMidOffset, -100000.0f, 100000.0f);
    p->heightRangeMultiplier    = ReadIniFloat(file, section, "fHeightRangeMultiplier", p->heightRangeMultiplier, 0.10f, 4.0f);
    p->farHeightMidOffset       = ReadIniFloat(file, section, "fFarHeightMidOffset", p->farHeightMidOffset, -100000.0f, 100000.0f);
    p->farHeightRangeMultiplier = ReadIniFloat(file, section, "fFarHeightRangeMultiplier", p->farHeightRangeMultiplier, 0.10f, 4.0f);
    p->fogBuildup              = ReadIniFloat(file, section, "fFogBuildup", p->fogBuildup, -100.0f, 100.0f);
    p->fogCapEffect             = ReadIniFloat(file, section, "fFogCapEffect", p->fogCapEffect, 0.0f, 4.0f);
    p->heightDensityEffect      = ReadIniFloat(file, section, "fHeightDensityEffect", p->heightDensityEffect, 0.0f, 4.0f);
}

static void ApplySettingsFile(FogSettings* out, const char* file) {
    if (!out || !file) return;
    out->enabled = ReadIniBool(file, "General", "bEnabled", out->enabled);
    out->exteriorEnabled = ReadIniBool(file, "General", "bExteriorEnabled", out->exteriorEnabled);
    out->interiorEnabled = ReadIniBool(file, "General", "bInteriorEnabled", out->interiorEnabled);
    out->skyLitInteriorPolicy = static_cast<u8>(ReadIniInt(file, "General", "iSkyLitInteriorPolicy", out->skyLitInteriorPolicy, 0, 2));
    out->debugLogLevel = static_cast<u8>(ReadIniInt(file, "General", "iDebugLog", out->debugLogLevel, 0, 2));

    ReadProfile(&out->exterior, file, "Exterior");
    ReadProfile(&out->interior, file, "Interior");

    u8 mask = out->weatherClassMask;
    const bool pleasant = ReadIniBool(file, "Weather", "bPleasant", (mask & 0x01u) != 0);
    const bool cloudy   = ReadIniBool(file, "Weather", "bCloudy",   (mask & 0x02u) != 0);
    const bool rainy    = ReadIniBool(file, "Weather", "bRainy",    (mask & 0x04u) != 0);
    const bool snow     = ReadIniBool(file, "Weather", "bSnow",     (mask & 0x08u) != 0);
    out->weatherClassMask = static_cast<u8>((pleasant ? 0x01u : 0u) |
                                            (cloudy   ? 0x02u : 0u) |
                                            (rainy    ? 0x04u : 0u) |
                                            (snow     ? 0x08u : 0u));
}

static FogSettings ReadSettingsFromDisk() {
    FogSettings result = DefaultSettings();
    char path[1024]{};
    if (BuildGameDirectoryFilePath("Data\\MCM\\Config\\FogControl\\settings.ini", path, sizeof(path))) {
        ApplySettingsFile(&result, path);
    }
    if (BuildGameDirectoryFilePath("Data\\MCM\\Settings\\FogControl.ini", path, sizeof(path))) {
        ApplySettingsFile(&result, path);
    }
    return result;
}

static FogSettings ReadPublishedSettings() {
    FogSettings copy{};
    for (;;) {
        const long before = _InterlockedCompareExchange(&g_settingsSequence, 0, 0);
        if (before & 1L) continue;
        memcpy(&copy, &g_publishedSettings, sizeof(copy));
        const long after = _InterlockedCompareExchange(&g_settingsSequence, 0, 0);
        if (before == after && !(after & 1L)) return copy;
    }
}

static void LogProfile(char* b, SIZE_T cap, SIZE_T& p, const char* name, const FogProfileSettings& v) {
    AppendText(b, cap, p, " "); AppendText(b, cap, p, name); AppendText(b, cap, p, "{start+"); AppendFloat3(b, cap, p, v.nearOffset);
    AppendText(b, cap, p, " end+"); AppendFloat3(b, cap, p, v.farOffset);
    AppendText(b, cap, p, " lengthx"); AppendFloat3(b, cap, p, v.fogLengthMultiplier);
    AppendText(b, cap, p, " buildup"); AppendFloat3(b, cap, p, v.fogBuildup);
    AppendText(b, cap, p, " capFx"); AppendFloat3(b, cap, p, v.fogCapEffect);
    AppendText(b, cap, p, " heightFx"); AppendFloat3(b, cap, p, v.heightDensityEffect); AppendChar(b, cap, p, '}');
}

static bool ProfileSettingsEqual(const FogProfileSettings& a, const FogProfileSettings& b) {
    return a.nearOffset == b.nearOffset &&
           a.farOffset == b.farOffset &&
           a.fogLengthMultiplier == b.fogLengthMultiplier &&
           a.heightMidOffset == b.heightMidOffset &&
           a.heightRangeMultiplier == b.heightRangeMultiplier &&
           a.farHeightMidOffset == b.farHeightMidOffset &&
           a.farHeightRangeMultiplier == b.farHeightRangeMultiplier &&
           a.fogBuildup == b.fogBuildup &&
           a.fogCapEffect == b.fogCapEffect &&
           a.heightDensityEffect == b.heightDensityEffect;
}

static bool SettingsEqual(const FogSettings& a, const FogSettings& b) {
    return a.enabled == b.enabled &&
           a.exteriorEnabled == b.exteriorEnabled &&
           a.interiorEnabled == b.interiorEnabled &&
           a.weatherClassMask == b.weatherClassMask &&
           a.skyLitInteriorPolicy == b.skyLitInteriorPolicy &&
           a.debugLogLevel == b.debugLogLevel &&
           ProfileSettingsEqual(a.exterior, b.exterior) &&
           ProfileSettingsEqual(a.interior, b.interior);
}

static void LogSettings(const char* prefix, const FogSettings& s) {
    char b[1200]{};
    SIZE_T p = 0;
    AppendText(b, sizeof(b), p, prefix);
    AppendText(b, sizeof(b), p, " enabled="); AppendU64(b, sizeof(b), p, s.enabled ? 1u : 0u);
    AppendText(b, sizeof(b), p, " exterior="); AppendU64(b, sizeof(b), p, s.exteriorEnabled ? 1u : 0u);
    AppendText(b, sizeof(b), p, " interior="); AppendU64(b, sizeof(b), p, s.interiorEnabled ? 1u : 0u);
    AppendText(b, sizeof(b), p, " weatherMask="); AppendHex(b, sizeof(b), p, s.weatherClassMask, 2);
    AppendText(b, sizeof(b), p, " skyLitPolicy="); AppendU64(b, sizeof(b), p, s.skyLitInteriorPolicy);
    AppendText(b, sizeof(b), p, " debug="); AppendU64(b, sizeof(b), p, s.debugLogLevel);
    LogProfile(b, sizeof(b), p, "ext", s.exterior);
    LogProfile(b, sizeof(b), p, "int", s.interior);
    AppendText(b, sizeof(b), p, "\r\n");
    LogRaw(b);
}

static bool PublishSettings(const FogSettings& s, const char* reason, bool force) {
    const FogSettings current = ReadPublishedSettings();
    if (!force && SettingsEqual(current, s)) return false;

    _InterlockedIncrement(&g_settingsSequence); // odd: writer owns snapshot
    memcpy(&g_publishedSettings, &s, sizeof(s));
    _InterlockedIncrement(&g_settingsSequence); // even: publish complete
    _InterlockedExchange(&g_debugLogLevel, static_cast<long>(s.debugLogLevel));
    if (force || s.debugLogLevel >= 2u) LogSettings(reason, s);
    return true;
}

static constexpr DWORD kWaitObject0 = 0u;
static constexpr DWORD kInfiniteWait = 0xFFFFFFFFu;
static constexpr DWORD kFileNotifyChangeFileName = 0x1u;
static constexpr DWORD kFileNotifyChangeSize = 0x8u;
static constexpr DWORD kFileNotifyChangeLastWrite = 0x10u;

static DWORD WINAPI SettingsWatcherThread(void* context) {
    HANDLE change = reinterpret_cast<HANDLE>(context);
    if (!change || change == INVALID_HANDLE_VALUE) return 0u;
    for (;;) {
        if (WaitForSingleObject(change, kInfiniteWait) != kWaitObject0) break;
        Sleep(100u);
        PublishSettings(ReadSettingsFromDisk(), "[Settings] live", false);
        if (!FindNextChangeNotification(change)) break;
    }
    FindCloseChangeNotification(change);
    return 0u;
}

static bool StartSettingsWatcher() {
    if (_InterlockedCompareExchange(&g_settingsWatcherStarted, 1, 0) != 0) return true;

    char path[1024]{};
    if (!BuildGameDirectoryFilePath("Data\\MCM", path, sizeof(path))) {
        _InterlockedExchange(&g_settingsWatcherStarted, 0);
        LogLine("[Settings] watcher unavailable: Data\\MCM path construction failed.");
        return false;
    }

    HANDLE change = FindFirstChangeNotificationA(
        path, TRUE, kFileNotifyChangeFileName | kFileNotifyChangeSize | kFileNotifyChangeLastWrite);
    if (!change || change == INVALID_HANDLE_VALUE) {
        _InterlockedExchange(&g_settingsWatcherStarted, 0);
        LogLine("[Settings] watcher unavailable: change notification creation failed.");
        return false;
    }

    DWORD threadId = 0;
    HANDLE thread = CreateThread(nullptr, 0, &SettingsWatcherThread, change, 0, &threadId);
    if (!thread || thread == INVALID_HANDLE_VALUE) {
        FindCloseChangeNotification(change);
        _InterlockedExchange(&g_settingsWatcherStarted, 0);
        LogLine("[Settings] watcher unavailable: thread creation failed.");
        return false;
    }

    CloseHandle(thread);
    LogLine("[Settings] live MCM synchronization active.");
    return true;
}

static bool OpenLog() {
    if (g_log != INVALID_HANDLE_VALUE) return true;
    char path[1024];
    if (!BuildF4SELogPath(path, sizeof(path))) return false;
    g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    return g_log != INVALID_HANDLE_VALUE;
}

static bool IsAccessibleAddress(const void* address) {
    if (!address) return false;
    MemoryBasicInformation mbi{};
    if (VirtualQuery(address, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
    if (mbi.state != MEM_COMMIT) return false;
    return (mbi.protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0u;
}

static bool IsExecutableAddress(const void* address) {
    if (!IsAccessibleAddress(address)) return false;
    MemoryBasicInformation mbi{};
    if (VirtualQuery(address, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
    const u32 p = mbi.protect & 0xFFu;
    return p == PAGE_EXECUTE || p == PAGE_EXECUTE_READ || p == PAGE_EXECUTE_READWRITE || p == 0x80u;
}

// Readability check for the resolver hook. ReadProcessMemory on our own process fails cleanly on
// uncommitted or unreadable memory, so a one-byte read per page answers the question without
// VirtualQuery. VirtualQuery returns the extent of the whole region around the address and the
// kernel finds that extent by walking the region's pages, so its cost grows with the region's size;
// with the game's own memory manager the heap regions are large. The startup checks above keep
// VirtualQuery: they run once and need the protection flags.
static bool IsReadableRange(const void* address, SIZE_T size) {
    if (!address || !size) return false;
    const u64 start = reinterpret_cast<u64>(address);
    if (start > ~0ULL - size) return false;
    const u64 lastPage = (start + size - 1u) & ~0xFFFULL;
    for (u64 at = start;;) {
        u8 probe = 0;
        SIZE_T got = 0;
        if (!ReadProcessMemory(g_process, reinterpret_cast<const void*>(at), &probe, 1u, &got) || got != 1u) return false;
        const u64 page = at & ~0xFFFULL;
        if (page >= lastPage) return true;
        at = page + 0x1000ULL;
    }
}

static bool BytesEqual(const u8* a, const u8* b, u32 count) {
    if (!a || !b) return false;
    for (u32 i = 0; i < count; ++i) if (a[i] != b[i]) return false;
    return true;
}

static bool ResolveSemanticAddressFromAddressLibrary(u32 runtime, u64 semanticId, bool requireExecutable, u8** outAddress, u64* outOffset) {
    if (!outAddress || !outOffset || !g_gameBase) return false;
    *outAddress = nullptr;
    *outOffset = 0;

    char relative[128];
    char path[1024];
    if (!BuildAddressLibraryRelativePath(runtime, relative, sizeof(relative)) ||
        !BuildGameDirectoryFilePath(relative, path, sizeof(path))) {
        LogLine("[AddressLibrary] FAILED to construct database path.");
        return false;
    }

    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        LogLine("[AddressLibrary] FAILED to open matching version database.");
        return false;
    }

    u64 count = 0;
    DWORD got = 0;
    if (!ReadFile(file, &count, sizeof(count), &got, nullptr) || got != sizeof(count) ||
        count == 0 || count > 10000000ULL) {
        CloseHandle(file);
        LogLine("[AddressLibrary] invalid database header.");
        return false;
    }

    static AddressMapping chunk[4096];
    u64 remaining = count;
    bool found = false;
    u64 offset = 0;
    while (remaining && !found) {
        const u32 entries = static_cast<u32>(remaining > 4096ULL ? 4096ULL : remaining);
        const DWORD wanted = entries * static_cast<DWORD>(sizeof(AddressMapping));
        got = 0;
        if (!ReadFile(file, chunk, wanted, &got, nullptr) || got != wanted) {
            CloseHandle(file);
            LogLine("[AddressLibrary] database truncated/read failed.");
            return false;
        }
        for (u32 i = 0; i < entries; ++i) {
            if (chunk[i].id == semanticId) {
                found = true;
                offset = chunk[i].offset;
                break;
            }
        }
        remaining -= entries;
    }
    CloseHandle(file);

    if (!found || !offset || offset > 0x7FFFFFFFULL) return false;
    u8* address = g_gameBase + offset;
    if (requireExecutable) {
        if (!IsExecutableAddress(address)) return false;
    } else if (!IsAccessibleAddress(address)) {
        return false;
    }
    *outAddress = address;
    *outOffset = offset;
    return true;
}

static u16 ReadU16(const void* p) { u16 v = 0; memcpy(&v, p, sizeof(v)); return v; }
static u32 ReadU32(const void* p) { u32 v = 0; memcpy(&v, p, sizeof(v)); return v; }

static bool ValidateResolverUnwind(u64 targetRva) {
    if (!g_gameBase || !targetRva || targetRva > 0xFFFFFFFFULL) return false;
    if (g_gameBase[0] != 'M' || g_gameBase[1] != 'Z') return false;
    const u32 peOffset = ReadU32(g_gameBase + 0x3C);
    u8* nt = g_gameBase + peOffset;
    if (!IsAccessibleAddress(nt) || nt[0] != 'P' || nt[1] != 'E' || nt[2] != 0 || nt[3] != 0) return false;
    u8* optional = nt + 24;
    if (ReadU16(optional) != 0x20Bu) return false;
    // PE32+ data directory begins at optional-header + 112. Directory 3 is Exception (.pdata).
    const u32 exceptionRva = ReadU32(optional + 112 + 3 * 8);
    const u32 exceptionSize = ReadU32(optional + 112 + 3 * 8 + 4);
    if (!exceptionRva || exceptionSize < 12u) return false;
    u8* table = g_gameBase + exceptionRva;
    if (!IsAccessibleAddress(table)) return false;
    const u32 count = exceptionSize / 12u;
    u32 lo = 0, hi = count;
    const u32 wanted = static_cast<u32>(targetRva);
    while (lo < hi) {
        const u32 mid = lo + (hi - lo) / 2u;
        const u32 begin = ReadU32(table + mid * 12u);
        if (begin < wanted) lo = mid + 1u; else hi = mid;
    }
    if (lo >= count) return false;
    u8* entry = table + lo * 12u;
    const u32 begin = ReadU32(entry);
    const u32 unwindRva = ReadU32(entry + 8);
    if (begin != wanted || !unwindRva) return false;
    u8* unwind = g_gameBase + unwindRva;
    if (!IsAccessibleAddress(unwind)) return false;
    return BytesEqual(unwind, kExpectedUnwindHeader8, sizeof(kExpectedUnwindHeader8));
}

static void WriteAbsoluteJump(u8* where, const void* destination) {
    where[0] = 0xFF; where[1] = 0x25;
    where[2] = 0; where[3] = 0; where[4] = 0; where[5] = 0;
    const u64 dst = reinterpret_cast<u64>(destination);
    memcpy(where + 6, &dst, sizeof(dst));
}

static bool FitsRel32(s64 value) { return value >= -2147483648LL && value <= 2147483647LL; }

static bool InstallBranchPoolHook(const F4SEInterface* f4se, u8* target, void* hook) {
    if (!f4se || !target || !hook || g_skyHookInstalled) return false;
    if (!BytesEqual(target, kSharedResolverPrefix6, sizeof(kSharedResolverPrefix6))) return false;
    if (!f4se->QueryInterface || !f4se->GetPluginHandle) return false;
    auto* tramp = reinterpret_cast<F4SETrampolineInterface*>(f4se->QueryInterface(7u));
    if (!tramp || tramp->interfaceVersion < 1u || !tramp->AllocateFromBranchPool) return false;
    u8* block = static_cast<u8*>(tramp->AllocateFromBranchPool(f4se->GetPluginHandle(), 64u));
    if (!block) return false;

    const u64 hookAddress = reinterpret_cast<u64>(hook);
    memcpy(block, &hookAddress, sizeof(hookAddress));
    memcpy(block + 8, target, kEntryPatchLength);
    WriteAbsoluteJump(block + 8 + kEntryPatchLength, target + kEntryPatchLength);
    FlushInstructionCache(g_process, block, 8u + kEntryPatchLength + 14u);

    const s64 rel = reinterpret_cast<s64>(block) - reinterpret_cast<s64>(target + 6);
    if (!FitsRel32(rel)) return false;
    const s32 rel32 = static_cast<s32>(rel);

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, kEntryPatchLength, PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
    u8 patch[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(patch + 2, &rel32, sizeof(rel32));
    memcpy(target, patch, sizeof(patch));
    FlushInstructionCache(g_process, target, sizeof(patch));
    DWORD ignored = 0;
    if (!VirtualProtect(target, kEntryPatchLength, oldProtect, &ignored)) return false;

    g_branchBlock = block;
    g_originalSkyFogResolver = reinterpret_cast<FogResolverFn>(block + 8);
    g_skyHookInstalled = true;
    return true;
}

static u8 WeatherFlags(const TESWeatherView* weather) {
    if (!weather) return 0u;
    return weather->weatherData[11];
}

static EnvironmentState ReadEnvironmentState() {
    EnvironmentState state{};
    state.kind = kEnvironmentUnknown;
    if (!g_playerSingleton) return state;

    PlayerCharacterView* player = *g_playerSingleton;
    if (!player) return state;
    TESObjectCELLView* cell = player->parentCell;
    if (!cell) return state;

    state.cellFormID = cell->formID;
    state.cellFlags = cell->cellFlags;
    state.kind = (cell->cellFlags & kCellFlagIsInterior) ? kEnvironmentInterior : kEnvironmentExterior;
    state.skyLitInterior = state.kind == kEnvironmentInterior &&
                           (cell->cellFlags & (kCellFlagShowSky | kCellFlagUseSkyLighting)) != 0u;
    return state;
}

static bool IsFiniteFloat(float value) {
    return ((FloatBits(value) >> 23) & 0xFFu) != 0xFFu;
}

static bool WeatherSelected(const TESWeatherView* weather, u8 mask) {
    if (!weather) return false;
    return (WeatherFlags(weather) & mask & 0x0Fu) != 0u;
}

static float Clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static float ComputeExteriorInfluence(const SkyView* sky, const FogSettings& settings) {
    if (!settings.enabled || !settings.exteriorEnabled || !sky || sky->mode != 3u || !sky->currentWeather) return 0.0f;
    const float incoming = WeatherSelected(sky->currentWeather, settings.weatherClassMask) ? 1.0f : 0.0f;
    if (!sky->lastWeather) return incoming;
    if (!IsFiniteFloat(sky->currentWeatherPct)) return 0.0f;
    const float pct = Clamp01(sky->currentWeatherPct);
    const float outgoing = WeatherSelected(sky->lastWeather, settings.weatherClassMask) ? 1.0f : 0.0f;
    return outgoing + (incoming - outgoing) * pct;
}

static float SelectSkyResolverProfile(const SkyView* sky, const FogSettings& settings, const EnvironmentState& environment,
                                      const FogProfileSettings** outProfile, ProfileKind* outKind) {
    if (outProfile) *outProfile = nullptr;
    if (outKind) *outKind = kProfileNone;
    if (!sky || !settings.enabled) return 0.0f;

    if (environment.kind == kEnvironmentInterior) {
        if (environment.skyLitInterior) {
            if (settings.skyLitInteriorPolicy == 0u) return 0.0f;
            if (settings.skyLitInteriorPolicy == 1u) {
                const float influence = ComputeExteriorInfluence(sky, settings);
                if (influence > 0.0f) {
                    if (outProfile) *outProfile = &settings.exterior;
                    if (outKind) *outKind = kProfileExterior;
                }
                return influence;
            }
        }
        if (!settings.interiorEnabled) return 0.0f;
        if (outProfile) *outProfile = &settings.interior;
        if (outKind) *outKind = kProfileInterior;
        return 1.0f;
    }

    if (environment.kind == kEnvironmentExterior) {
        const float influence = ComputeExteriorInfluence(sky, settings);
        if (influence > 0.0f) {
            if (outProfile) *outProfile = &settings.exterior;
            if (outKind) *outKind = kProfileExterior;
        }
        return influence;
    }

    return 0.0f;
}

static float BlendMultiplier(float configured, float influence) {
    return 1.0f + (configured - 1.0f) * influence;
}

static bool ValidBaseFog(const FogState& b) {
    const float* v = reinterpret_cast<const float*>(&b);
    for (u32 i = 0; i < sizeof(FogState) / sizeof(float); ++i) if (!IsFiniteFloat(v[i])) return false;
    return true;
}

static float ClampRange(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// User-facing Fog Buildup is centered at zero: negative = earlier buildup, positive = later.
// Map -100..+100 to 0.25x..4.0x without CRT math. The negative branch is reciprocal,
// making the mapping continuous with the same first derivative at the neutral point.
static float PowerMultiplierFromBuildup(float buildup) {
    const float x = ClampRange(buildup, -100.0f, 100.0f) * 0.01f;
    if (x >= 0.0f) return 1.0f + 3.0f * x;
    return 1.0f / (1.0f - 3.0f * x);
}

static void ApplyHeightProfilePair(float baseMid, float baseRange, float offset, float rangeMultiplier,
                                   float influence, float* outMid, float* outRange) {
    if (!outMid || !outRange) return;
    *outMid = baseMid;
    *outRange = baseRange;

    // Bethesda's exact 0/0 pair is a disabled-ramp sentinel in renderer packing.
    // Preserve it as a pair instead of creating nonzero Mid with zero Range.
    if (baseMid == 0.0f && baseRange == 0.0f) return;
    if (baseRange == 0.0f) return;

    const float mid = baseMid + offset * influence;
    const float range = baseRange * BlendMultiplier(rangeMultiplier, influence);
    if (!IsFiniteFloat(mid) || !IsFiniteFloat(range) || range == 0.0f) return;
    if (mid < -5000000.0f || mid > 5000000.0f || range < -1000000.0f || range > 1000000.0f) return;

    *outMid = mid;
    *outRange = range;
}

static FogState ApplyFogProfile(SkyView* sky, const FogState& base, float influence, const FogProfileSettings* p) {
    if (!sky || !p || influence <= 0.0f || !ValidBaseFog(base)) return base;
    if (!IsFiniteFloat(influence)) return base;
    influence = Clamp01(influence);

    FogState out = base;

    // Distance is authored as a start/end pair, but the renderer consumes span = Far - Near.
    // Scale the span rather than the absolute Far coordinate so a positive length multiplier
    // preserves Far > Near even after the user moves Fog Start.
    const float baseSpan = base.farDistance - base.nearDistance;
    if (IsFiniteFloat(baseSpan) && baseSpan > 0.0f) {
        const float newNear = base.nearDistance + p->nearOffset * influence;
        const float newSpan = baseSpan * BlendMultiplier(p->fogLengthMultiplier, influence);
        const float newFar = newNear + newSpan + p->farOffset * influence;
        const float finalSpan = newFar - newNear;
        if (IsFiniteFloat(newNear) && IsFiniteFloat(newSpan) && IsFiniteFloat(newFar) && IsFiniteFloat(finalSpan) &&
            finalSpan > 0.001f && finalSpan <= 5000000.0f &&
            newNear >= -5000000.0f && newNear <= 5000000.0f &&
            newFar >= -5000000.0f && newFar <= 5000000.0f) {
            out.nearDistance = newNear;
            out.farDistance = newFar;
        }
    }

    ApplyHeightProfilePair(base.heightMid, base.heightRange, p->heightMidOffset,
                           p->heightRangeMultiplier, influence, &out.heightMid, &out.heightRange);
    ApplyHeightProfilePair(base.farHeightMid, base.farHeightRange, p->farHeightMidOffset,
                           p->farHeightRangeMultiplier, influence, &out.farHeightMid, &out.farHeightRange);

    // Power is an exponent over t in [0,1], but the MCM exposes a perceptual buildup bias.
    // Negative values move buildup earlier; positive values move it later. Apply transition
    // influence in bias-space so zero is always Bethesda-neutral, then map to a positive multiplier.
    if (base.power > 0.0f) {
        const float multiplier = PowerMultiplierFromBuildup(p->fogBuildup * influence);
        const float candidate = base.power * multiplier;
        if (IsFiniteFloat(candidate) && candidate >= 0.001f && candidate <= 32.0f) out.power = candidate;
    }

    // Clamp's semantic neutral point is 1 (no cap). Scale Bethesda's deviation from 1 rather
    // than multiplying the raw value. Only apply this semantic transform to the normal 0..1 domain.
    if (base.clamp >= 0.0f && base.clamp <= 1.0f) {
        const float effect = BlendMultiplier(p->fogCapEffect, influence);
        const float candidate = 1.0f - (1.0f - base.clamp) * effect;
        if (IsFiniteFloat(candidate)) out.clamp = ClampRange(candidate, 0.0f, 1.0f);
    }

    // High Density Scale's semantic neutral point is also 1. Scale only the authored deviation.
    // Negative density is never generated; broad positive values remain possible for modded sources.
    if (base.highDensityScale >= 0.0f) {
        const float effect = BlendMultiplier(p->heightDensityEffect, influence);
        const float candidate = 1.0f + (base.highDensityScale - 1.0f) * effect;
        if (IsFiniteFloat(candidate)) out.highDensityScale = ClampRange(candidate, 0.0f, 16.0f);
    }

    if (!ValidBaseFog(out)) return base;
    if (!(out.farDistance > out.nearDistance) || out.power <= 0.0f || out.clamp < 0.0f ||
        out.highDensityScale < 0.0f) return base;

    WriteFogState(sky, out);
    return out;
}

// The hook reads each weather's flags at weatherData[11] (+0xA77), so everything up to that byte must be readable.
static constexpr SIZE_T kWeatherReadExtent = __builtin_offsetof(TESWeatherView, weatherData) + 12u;

static bool LiveFogContractLooksValid(const SkyView* sky) {
    if (!sky || sky->mode > 3u) return false;
    const FogState f = ReadFogState(sky);
    if (!ValidBaseFog(f)) return false;
    if (!(f.farDistance > f.nearDistance) || f.power <= 0.0f || f.clamp < 0.0f || f.highDensityScale < 0.0f) return false;
    if (sky->currentWeather && !IsReadableRange(sky->currentWeather, kWeatherReadExtent)) return false;
    if (sky->lastWeather && !IsReadableRange(sky->lastWeather, kWeatherReadExtent)) return false;
    return true;
}

static bool EnsureLiveQualification(SkyView* sky) {
    if (_InterlockedCompareExchange(&g_liveQualified, 0, 0) != 0) return true;
    if (!LiveFogContractLooksValid(sky)) {
        if (_InterlockedCompareExchange(&g_liveQualificationLogged, 1, 0) == 0) {
            LogLine("[Qualification] first-call semantic contract pending; Fog Control writes are disabled until a valid resolved Sky snapshot is observed.");
            if (g_log != INVALID_HANDLE_VALUE) FlushFileBuffers(g_log);
        }
        return false;
    }
    _InterlockedExchange(&g_liveQualified, 1);
    LogLine("[Qualification] live resolved-Sky semantic contract=PASS; family write path activated.");
    if (g_log != INVALID_HANDLE_VALUE) FlushFileBuffers(g_log);
    return true;
}

static __declspec(noinline) void HookSkyFogResolver(SkyView* sky) {
    FogResolverFn original = g_originalSkyFogResolver;
    if (original) original(sky);
    if (!sky) return;
    if (g_runtimeProfile && g_runtimeProfile->family != kFamilyAE && !EnsureLiveQualification(sky)) return;

    const EnvironmentState environment = ReadEnvironmentState();
    const FogState baseFog = ReadFogState(sky);
    const FogSettings settings = ReadPublishedSettings();
    const FogProfileSettings* profile = nullptr;
    ProfileKind profileKind = kProfileNone;
    const float influence = SelectSkyResolverProfile(sky, settings, environment, &profile, &profileKind);
    ApplyFogProfile(sky, baseFog, influence, profile);
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const F4SEInterface* f4se, PluginInfo* info) {
    if (info) {
        info->infoVersion = 1;
        info->name = "FogControl";
        info->version = kPluginVersion;
    }
    if (!f4se || !info || f4se->isEditor) return false;
    return SelectRuntimeProfile(f4se->runtimeVersion) != nullptr;
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Preload(const F4SEInterface*) {
    return true;
}

static bool ResolveAndLog(const char* label, u64 id, bool executable, u8** address, u64* offset) {
    if (!ResolveSemanticAddressFromAddressLibrary(g_runtimeVersion, id, executable, address, offset)) {
        LogRaw("[AddressLibrary] "); LogRaw(label); LogRaw(" id=");
        char b[64]{}; SIZE_T p = 0; AppendU64(b, sizeof(b), p, id); AppendText(b, sizeof(b), p, " FAILED\r\n"); LogRaw(b);
        return false;
    }
    char b[320]{}; SIZE_T p = 0;
    AppendText(b, sizeof(b), p, "[AddressLibrary] "); AppendText(b, sizeof(b), p, label);
    AppendText(b, sizeof(b), p, " id="); AppendU64(b, sizeof(b), p, id);
    AppendText(b, sizeof(b), p, " rva="); AppendHex(b, sizeof(b), p, *offset, 8);
    AppendText(b, sizeof(b), p, " address="); AppendHex(b, sizeof(b), p, reinterpret_cast<u64>(*address), 16);
    AppendText(b, sizeof(b), p, "\r\n"); LogRaw(b);
    return true;
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Load(const F4SEInterface* f4se) {
    if (!f4se || f4se->isEditor) return false;
    g_runtimeVersion = f4se->runtimeVersion;
    g_runtimeProfile = SelectRuntimeProfile(g_runtimeVersion);
    if (!g_runtimeProfile) return false;

    const FogSettings initialSettings = ReadSettingsFromDisk();
    _InterlockedExchange(&g_debugLogLevel, static_cast<long>(initialSettings.debugLogLevel));

    g_process = GetCurrentProcess();
    g_gameBase = reinterpret_cast<u8*>(GetModuleHandleA("Fallout4.exe"));
    if (!g_gameBase) g_gameBase = reinterpret_cast<u8*>(GetModuleHandleA(nullptr));
    if (!g_gameBase) return false;
    if (!OpenLog()) return false;

    LogLine("=== Fog Control 1.0 ===");
    char startup[320]{}; SIZE_T sp = 0;
    const RuntimeVersionParts v = DecodeRuntimeVersion(g_runtimeVersion);
    AppendText(startup, sizeof(startup), sp, "[Startup] runtime=");
    AppendU64(startup, sizeof(startup), sp, v.major); AppendChar(startup, sizeof(startup), sp, '.');
    AppendU64(startup, sizeof(startup), sp, v.minor); AppendChar(startup, sizeof(startup), sp, '.');
    AppendU64(startup, sizeof(startup), sp, v.patch); AppendChar(startup, sizeof(startup), sp, '.');
    AppendU64(startup, sizeof(startup), sp, v.build);
    AppendText(startup, sizeof(startup), sp, " F4SE="); AppendHex(startup, sizeof(startup), sp, f4se->f4seVersion, 8);
    AppendText(startup, sizeof(startup), sp, " family="); AppendText(startup, sizeof(startup), sp, g_runtimeProfile->name);
    AppendText(startup, sizeof(startup), sp, "\r\n"); LogRaw(startup);

    u8 *updateColors = nullptr, *setColor = nullptr, *setWeather = nullptr, *playerAddress = nullptr;
    u64 fogRva=0, playerRva=0, updateRva=0, colorRva=0, weatherRva=0;
    if (!ResolveAndLog("Sky::FogResolver", g_runtimeProfile->fogResolverId, true, &g_skyFogResolver, &fogRva)) return false;
    if (!ResolveAndLog("Player singleton", g_runtimeProfile->playerSingletonId, false, &playerAddress, &playerRva)) return false;
    if (!ResolveAndLog("Sky::UpdateColors", g_runtimeProfile->updateColorsId, true, &updateColors, &updateRva)) return false;
    if (!ResolveAndLog("Sky::SetColor", g_runtimeProfile->setColorId, true, &setColor, &colorRva)) return false;
    if (!ResolveAndLog("Sky::SetWeather", g_runtimeProfile->setWeatherId, true, &setWeather, &weatherRva)) return false;
    g_playerSingleton = reinterpret_cast<PlayerCharacterView**>(playerAddress);

    if (!(updateRva < fogRva && fogRva < colorRva && colorRva < weatherRva)) {
        LogLine("[Compatibility] semantic Sky ordering=FAIL; plugin not activated.");
        return false;
    }
    LogLine("[Compatibility] semantic Sky ordering=PASS.");

    if (!ValidateResolverUnwind(fogRva)) {
        LogLine("[Compatibility] shared resolver unwind identity=FAIL; target not patched.");
        return false;
    }
    LogLine("[Compatibility] shared resolver unwind identity=PASS.");

    if (!BytesEqual(g_skyFogResolver, kSharedResolverPrefix6, sizeof(kSharedResolverPrefix6))) {
        LogLine("[Compatibility] shared 6-byte resolver contract=FAIL; target not patched.");
        return false;
    }
    LogLine("[Compatibility] shared 6-byte resolver contract=PASS.");
    if (g_runtimeProfile->family == kFamilyAE) {
        if (!BytesEqual(g_skyFogResolver, kAEExteriorFogResolverPrefix32, sizeof(kAEExteriorFogResolverPrefix32))) {
            LogLine("[Compatibility] AE 32-byte resolver identity=FAIL; target not patched.");
            return false;
        }
        LogLine("[Compatibility] AE 32-byte resolver identity=PASS.");
        _InterlockedExchange(&g_liveQualified, 1);
        LogLine("[Qualification] AE family active-write path enabled after startup contract checks.");
    } else {
        LogLine("[Qualification] OG/NG family requires first-call live resolved-Sky qualification before writes.");
    }

    PublishSettings(initialSettings, "[Settings] initial", true);

    if (!InstallBranchPoolHook(f4se, g_skyFogResolver, reinterpret_cast<void*>(&HookSkyFogResolver))) {
        LogLine("[Capability] F4SE branch-pool Sky fog hook install=FAIL.");
        return false;
    }
    LogLine("[Capability] F4SE branch-pool Sky fog hook install=PASS.");
    StartSettingsWatcher();
    if (g_log != INVALID_HANDLE_VALUE) FlushFileBuffers(g_log);
    return true;
}

extern "C" BOOL WINAPI DllMain(HMODULE, DWORD, void*) {
    return TRUE;
}
