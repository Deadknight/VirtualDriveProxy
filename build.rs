fn main() {
    println!("cargo:rerun-if-env-changed=VD_CPP_BUILD");
    println!("cargo:rerun-if-env-changed=VD_WASI_LIB");
    if std::env::var_os("CARGO_FEATURE_RENDERER").is_none() {
        return;
    }
    let root = std::env::var("VD_CPP_BUILD").expect("Use tools/build.sh --revforge");
    let cxx = std::env::var("VD_WASI_LIB").expect("WASI libc++ library directory missing");
    println!("cargo:rustc-link-search=native={root}");
    println!("cargo:rustc-link-search=native={root}/upstream");
    println!("cargo:rustc-link-search=native={cxx}");
    println!("cargo:rustc-link-lib=static=vd_proxy_core");
    println!("cargo:rustc-link-lib=static=revforge");
    println!("cargo:rustc-link-lib=static=c++");
    println!("cargo:rustc-link-lib=static=c++abi");
    for path in [
        format!("{root}/libvd_proxy_core.a"),
        format!("{root}/upstream/librevforge.a"),
    ] {
        println!("cargo:rerun-if-changed={path}");
    }
}
