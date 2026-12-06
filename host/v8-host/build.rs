// ============================================================================
// host/v8-host/build.rs — Link Hokka's compiled Goose static library
// ============================================================================
//
// WHY
//   Links the Rust V8 trampoline directly against build/libhokka_core.a
//   produced by Goose v2026.5, so V8 tests exercise the exact same Goose core.
//
// WHAT
//   Instructs Cargo to search ../../build for static library hokka_core and
//   rerun whenever libhokka_core.a changes.
//
// WHERE
//   cargo build ──runs──▶ build.rs ──links──▶ build/libhokka_core.a
//
// INVARIANTS
//   - build/libhokka_core.a must be built before cargo build/test.
//
// MONOGRAPH   [M:Y8] [M:0.5.2§9.6] [M:V0]
// ============================================================================

use std::path::PathBuf;

fn main() {
    let manifest_dir = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let build_dir = manifest_dir.join("../../build").canonicalize().expect(
        "build/ directory not found; run `make core` before building host/v8-host",
    );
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
    }
    println!("cargo:rerun-if-changed={}", build_dir.join("libhokka_core.a").display());
}
