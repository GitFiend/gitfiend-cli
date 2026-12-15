//! Compiles the Pithy source to C with the Pithy compiler, used as a library,
//! then the C to objects, which Cargo links into the program.

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{exit, Command};

fn main() {
  if let Err(message) = build() {
    eprintln!("{message}");
    exit(1);
  }
}

fn build() -> Result<(), String> {
  println!("cargo:rerun-if-env-changed=CC");
  println!("cargo:rerun-if-changed=pithy.mod");
  let out = PathBuf::from(env::var_os("OUT_DIR").ok_or("OUT_DIR is not set")?);

  let packages = pithy::load(Path::new("."))?;
  for p in &packages {
    // The directory, so that a file added to the package is seen too.
    let dir = p.path.strip_prefix("gitfiend/").unwrap_or("main.pithy");
    println!("cargo:rerun-if-changed={dir}");
    if !p.links.is_empty() {
      return Err(format!("{}: cargo/build.rs does not link C libraries yet", p.path));
    }
  }

  let program = pithy::compile("gitfiend", &packages, pithy::Options::default())?;
  let c = out.join("gitfiend.c");
  fs::write(&c, program.single()).map_err(|e| format!("cannot write {}: {e}", c.display()))?;
  compile(&c, &out.join("gitfiend.o"))?;
  for (i, file) in packages.iter().flat_map(|p| &p.c_files).enumerate() {
    compile(file, &out.join(format!("package{i}.o")))?;
  }
  println!("cargo:rustc-link-arg-bins=-lm");
  Ok(())
}

/// Compiles a C file, with the flags `pithy build --release` uses, and has
/// Cargo link the object.
fn compile(c: &Path, object: &Path) -> Result<(), String> {
  let cc = pithy::cc::compiler();
  let status = Command::new(&cc)
    .args(["-std=c11", "-O2", "-ffunction-sections", "-fdata-sections", "-c", "-o"])
    .arg(object)
    .arg(c)
    .status()
    .map_err(|e| format!("cannot run the C compiler `{cc}`: {e}"))?;
  if !status.success() {
    return Err(format!("the C compiler failed on {}", c.display()));
  }
  println!("cargo:rustc-link-arg-bins={}", object.display());
  Ok(())
}
