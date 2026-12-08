import pathlib,re
s=(pathlib.Path(__file__).resolve().parents[1]/'Plugin/src/FogControl.cpp').read_text()
assert 'kPluginVersion = 100u' in s
assert '"FogControl"' in s and '"MinisterWody"' in s
assert 'float farOffset;' in s
assert 'newNear + newSpan + p->farOffset * influence' in s
assert 'PowerMultiplierFromBuildup(p->fogBuildup * influence)' in s
assert 'sky->fogDistances[2] =' not in s and 'sky->fogDistances[3] =' not in s
assert 'sky->fogHeight =' not in s
assert 'g_originalInteriorTransitionResolver' not in s
assert 'VirtualAlloc' not in s
assert 'AllocateFromBranchPool' in s and 'kEntryPatchLength = 6u' in s
assert '{ kFamilyOG, "OG", 153929ULL, 412034ULL, 1037177ULL, 1447162ULL, 1244028ULL }' in s
assert '{ kFamilyNG, "NG", 2208850ULL, 2690919ULL, 2208849ULL, 2208855ULL, 2208859ULL }' in s
assert '{ kFamilyAE, "AE", 2208850ULL, 4798212ULL, 2208849ULL, 2208855ULL, 2208859ULL }' in s
assert 'kExpectedUnwindHeader8' in s
# Active profile always writes once after valid result.
body=s[s.index('static FogState ApplyFogProfile'):s.index('static bool LiveFogContractLooksValid')]
assert body.count('WriteFogState(sky, out);')==1
# 1.0: nothing on the resolver hook path calls VirtualQuery; the OG/NG qualification uses read probes.
q=s[s.index('static bool LiveFogContractLooksValid'):s.index('static bool EnsureLiveQualification')]
assert 'IsReadableRange(sky->currentWeather, kWeatherReadExtent)' in q and 'IsReadableRange(sky->lastWeather, kWeatherReadExtent)' in q
assert 'IsAccessibleAddress' not in q and 'VirtualQuery' not in q
h=s[s.index('static __declspec(noinline) void HookSkyFogResolver'):s.index('extern "C" __declspec(dllexport) bool F4SEPlugin_Query')]
assert 'VirtualQuery' not in h and 'IsAccessible' not in h
r=s[s.index('static bool IsReadableRange'):s.index('static bool BytesEqual')]
assert 'ReadProcessMemory(' in r and 'VirtualQuery(' not in r
assert 'kWeatherReadExtent = __builtin_offsetof(TESWeatherView, weatherData) + 12u' in s
print('PASS: 1.0 source retains the nine-field boundary, universal 6-byte hook, runtime profiles, neutral Fog End transform, and VirtualQuery-free resolver hook path')
