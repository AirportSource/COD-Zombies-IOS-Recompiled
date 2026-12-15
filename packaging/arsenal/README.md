# Stable Arsenal packaging

The [preview conversion stages](../../tools/arsenal) supply the compiled catalogue, maps, graphics, mix and non-lab host sources. Use the same external build workspace and Python environment as that pipeline. Keep game inputs, generated code, profiles, credentials and signing keys outside the Git checkout.

Set these environment variables before running the build on Windows.

| Variable | Local input |
| --- | --- |
| `ARSENAL_WORK` | Prepared `ios135/arsenal10` stage beside `arsenal9`, including `run.c`, `engine.c` and generated headers |
| `CODZ_STOCK` | Verified 1.5.0 import's original `data` folder |
| `CODZ_SOURCE` | Converted Arsenal directory containing the reference `data` folder |
| `CODZ_DELTA` | Dedicated output directory outside this checkout for the generated patches |

Before generating patches, copy the converted data to a separate staging directory. Set `CODZ_SOURCE` to that directory. With the conversion toolchain on PYTHONPATH, run `python packaging/arsenal/ads_mesh.py ORIGINAL_MAIN.dz STAGED_MAIN.dz` using the previous converted catalogue as input and the staged `data/_main.dz` as output. This step uses the local high-resolution archive and the model manifest in `arsenal9/cache`. It restores sub-unit precision in the animated view models. Only the two upgraded optics use the new red disc geometry.

1. Run `python packaging/arsenal/delta.py`, followed by `python packaging/arsenal/audio.py`. The latter requires NumPy. Both packaging scripts read these outputs.
2. Use the [publisher checklist](../UPDATES.md#publisher-checklist) with the normal package identities and signing material. The Android build imports the prepared conversion modules. Keep their Python dependencies, including the SDK and Dade, on the build environment's Python path.
3. Run `python tests/updates/test_ads_mesh.py ORIGINAL_MAIN.dz STAGED_MAIN.dz RELEASE_DIRECTORY` to check the scope of the catalogue changes. Run `python tests/updates/test_arsenal_data.py <toolchain> <release-directory> <android-build>` to decode both APKs, compare the reconstructed maps with the reference and test profile migration. Run the existing Android, Windows and shortcut tests under `tests/updates`.

The patch format uses big-endian integers. Following the CZP1 magic and final byte count, a positive length copies that many bytes from the next original offset. A negative length introduces literal bytes. Both clients validate the final SHA-256. The original verified files stay intact.

The Android CZA1 bank stores 64-frame blocks of stereo PCM at the original rate using peak-scaled nine-bit samples. Identical channels share a block. This is lossy compression. The v0.3.14 bank retains all 23,094,117 frames and measured 53.0 dB signal-to-noise ratio against the source. Windows retains the original PCM.

Android imports the stable profile once into the new runtime's private directory, skipping any existing destination files. It leaves the original and the separate preview alone. Windows continues reading the regular encrypted slots until a verified sign-in replaces the active account.
