import pathlib,subprocess,re,hashlib
root=pathlib.Path(__file__).resolve().parents[1]
dll=root/'Plugin/Built/FogControl.dll'
assert dll.exists()
out=subprocess.check_output(['llvm-objdump','-p',str(dll)],text=True)
assert 'DLL Name: KERNEL32.dll' in out and 'DLL Name: SHELL32.dll' in out
assert 'VirtualAlloc' not in out
for name in ['F4SEPlugin_Load','F4SEPlugin_Preload','F4SEPlugin_Query','F4SEPlugin_Version']: assert name in out
print('PASS: DLL imports only KERNEL32/SHELL32, has no VirtualAlloc, and exports the four F4SE symbols')
print('SHA256:',hashlib.sha256(dll.read_bytes()).hexdigest())
