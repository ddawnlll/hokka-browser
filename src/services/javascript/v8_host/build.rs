// ============================================================================
// src/services/javascript/v8_host/build.rs — Link Hokka's compiled Goose static library
// ============================================================================
//
// WHY
//   Links the Rust V8 trampoline directly against build/libhokka_core.a
//   produced by Goose v2026.5, so V8 tests exercise the exact same Goose core.
//
// WHAT
//   Instructs Cargo to search ../../build for static library hokka_core and
//   rerun whenever libhokka_core.a (Unix) or hokka_core.lib (Windows) changes.
//   Compiles the engine-neutral primitives src/services/javascript/primitives.c and the shells'
//   JS ABI implementation src/services/javascript/v8_abi.c into this crate's static
//   library, so every shell linking hokka_v8 also links them [M:JS_ABI].
//   On Windows also links the system libraries the WinHTTP broker and
//   DirectWrite/Direct2D rendering need.
//
// WHERE
//   cargo build ──runs──▶ build.rs ──links──▶ build/libhokka_core.a
//                                  └─compiles─▶ src/services/javascript/primitives.c, src/services/javascript/v8_abi.c (cc crate)
//
// INVARIANTS
//   - build/libhokka_core.a must be built before cargo build/test.
//
// MONOGRAPH   [M:Y8] [M:0.5.2§9.6] [M:V0] [M:JS_ABI] [M:PORTABILITY]
// ============================================================================

use std::path::PathBuf;

fn main() {
    let manifest_dir = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    // Repo root is the nearest ancestor carrying VERSION (depth-independent:
    // this crate now lives at src/services/javascript/v8_host, #282 B8).
    let repo_root = manifest_dir
        .ancestors()
        .skip(1)
        .find(|ancestor| ancestor.join("VERSION").is_file())
        .map(|ancestor| ancestor.to_path_buf())
        .unwrap_or_else(|| manifest_dir.join("../../../.."));
    let raw_build_dir = repo_root.join("build");
    if !raw_build_dir.exists() {
        panic!("build/ directory not found at {}; run `make core` before building src/services/javascript/v8_host", raw_build_dir.display());
    }
    // canonicalize() can return EACCES inside restricted sandboxes when walking parent folders; fall back safely.
    let build_dir = raw_build_dir.canonicalize().unwrap_or(raw_build_dir);
    // link.exe rejects \\?\ verbatim paths from canonicalize(); strip the prefix.
    #[cfg(target_os = "windows")]
    let build_dir = PathBuf::from(build_dir.to_string_lossy().trim_start_matches(r"\\?\").to_string());
    // Shared JS primitives first: they reference hokka_core, so single-pass
    // linkers must see them before it.
    // hokka_js_v8.c implements the shells' engine-neutral ABI on top of V8.
    let js_dir = manifest_dir.join("..");
    let src_dir = repo_root.join("src");
    cc::Build::new()
        .file(js_dir.join("primitives.c"))
        .file(js_dir.join("v8_abi.c"))
        .include(&src_dir)
        .warnings(true)
        .compile("hokka_js_prims");
    for f in ["primitives.c", "primitives.h", "v8_abi.c", "js_abi.h", "v8_runtime.h"] {
        println!("cargo:rerun-if-changed={}", js_dir.join(f).display());
    }

    println!("cargo:rustc-link-search=native={}", build_dir.display());
    println!("cargo:rustc-link-lib=static:-bundle=hokka_core");
    #[cfg(target_os = "macos")]
    {
        println!("cargo:rustc-link-lib=framework=CoreText");
        println!("cargo:rustc-link-lib=framework=CoreGraphics");
        println!("cargo:rustc-link-lib=framework=CoreFoundation");
        println!("cargo:rustc-link-lib=framework=ImageIO");
    }
    #[cfg(target_os = "linux")]
    {
        if std::process::Command::new("pkg-config")
            .args(["--exists", "harfbuzz", "freetype2"])
            .status()
            .map(|s| s.success())
            .unwrap_or(false)
        {
            println!("cargo:rustc-link-lib=harfbuzz");
            println!("cargo:rustc-link-lib=freetype");
        }
        if std::process::Command::new("pkg-config")
            .args(["--exists", "libpng16"])
            .status()
            .map(|s| s.success())
            .unwrap_or(false)
        {
            println!("cargo:rustc-link-lib=png16");
        }
        if std::process::Command::new("pkg-config")
            .args(["--exists", "libjpeg"])
            .status()
            .map(|s| s.success())
            .unwrap_or(false)
        {
            println!("cargo:rustc-link-lib=jpeg");
        }
    }
    #[cfg(target_os = "windows")]
    {
        // static:-bundle=hokka_core resolves to build/hokka_core.lib on MSVC.
        println!("cargo:rerun-if-changed={}", build_dir.join("hokka_core.lib").display());
        for lib in [
            "dwrite", "d2d1", "windowscodecs", "ole32", "winhttp", "psapi",
            "user32", "gdi32", "advapi32", "shell32",
        ] {
            println!("cargo:rustc-link-lib={}", lib);
        }
    }
    println!("cargo:rerun-if-changed={}", build_dir.join("libhokka_core.a").display());
}
