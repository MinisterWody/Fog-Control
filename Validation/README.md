# Validation

The scripts in this directory cover Fog Control's stable behavior contract, binary surface, diagnostics, MCM structure, source invariants, and runtime-profile corpus checks.

From the repository root:

```bash
python Validation/test_behavior.py
python Validation/test_binary.py
python Validation/test_diagnostics.py
python Validation/test_mcm.py
python Validation/test_source.py
python Validation/test_runtime_profiles.py
```

`test_binary.py` requires `llvm-objdump` on `PATH`.

`test_runtime_profiles.py` uses the private seven-runtime executable/Address Library corpus when it is available at `/mnt/data/Fallout exe+bin.zip`; otherwise it reports `SKIP` and exits successfully. The corpus is not distributed with the repository.
