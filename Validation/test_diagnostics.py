import pathlib
s=(pathlib.Path(__file__).resolve().parents[1]/'Plugin/src/FogControl.cpp').read_text()
assert 'static volatile long g_debugLogLevel = 1' in s
assert '_InterlockedCompareExchange(&g_debugLogLevel, 0, 0) <= 0' in s
assert 's.debugLogLevel = 1u' in s
assert '_InterlockedExchange(&g_debugLogLevel, static_cast<long>(initialSettings.debugLogLevel));' in s
assert 'force || s.debugLogLevel >= 2u' in s
print('PASS: diagnostics retain Off / Errors / Verbose semantics with Errors default')
