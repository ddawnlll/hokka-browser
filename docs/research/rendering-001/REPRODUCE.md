# Reproduction Guide (`rendering-001`)

All commands run from the repository root (`/Users/hootie/src/hokka-browser`) at commit `accb4a324da7b9e91dd0f87969f090500bd20cab` (branch `research/rendering-001`).

## 1. Generate Deterministic Fixtures & Verify Checksums
```bash
python3 research/rendering-001/harness/generate_fixtures.py
shasum -a 256 -c research/rendering-001/fixtures/MANIFEST.sha256
```

## 2. Engine-Level Scaling Benchmark (`build/hokka` CLI)
```bash
python3 research/rendering-001/harness/engine_scaling.py
# Outputs: docs/research/rendering-001/raw/engine_scaling.{json,csv}
```

## 3. Native `Hokka.app` Scroll & `footprint -j` Profiling (`R05`, `R15`)
```bash
python3 research/rendering-001/harness/hokka_gui_bench.py
# Outputs: docs/research/rendering-001/raw/hokka_gui_bench.json and traces/
```

## 4. Cross-Browser Native GUI Comparison (`Hokka.app` vs Chrome vs Firefox vs Safari)
```bash
python3 research/rendering-001/harness/gui_cross_browser.py
# Outputs: docs/research/rendering-001/raw/gui_cross_browser.{json,csv} and screenshots/
```

## 5. `R16` Isolated Rendering Backend Microbenchmark
```bash
SDK_PATH="$(xcrun --show-sdk-path)"
xcrun clang -isysroot "$SDK_PATH" -fobjc-arc -O2 \
  -I.toolchain/wgpu-v29.0.1.1-macos-aarch64/include \
  research/rendering-001/prototypes/r16_microbench.m \
  -Lbuild/Hokka.app/Contents/Frameworks -lwgpu_native \
  -Wl,-rpath,@executable_path/../../../build/Hokka.app/Contents/Frameworks \
  -framework Foundation -framework CoreGraphics -framework Metal \
  -o research/rendering-001/prototypes/r16_microbench
./research/rendering-001/prototypes/r16_microbench | tee docs/research/rendering-001/raw/r16_microbench.jsonl
```

## 6. Tab Lifecycle Judge (`R13`) & Chart Regeneration
```bash
python3 judges/m4_lifecycle_judge.py
python3 research/rendering-001/analysis/make_charts.py
```
