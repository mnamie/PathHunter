//! Embeds `assets/icon.ico` as the executable's icon (what Explorer, shortcuts
//! and the taskbar's pinned entry show). The running window's icon is set
//! separately in `main.rs`, because eframe otherwise installs its own default.

fn main() {
    println!("cargo:rerun-if-changed=assets/icon.ico");

    // winresource is a host-Windows build dependency (it drives the SDK's rc.exe),
    // so only embed when both building on and for Windows.
    #[cfg(windows)]
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        winresource::WindowsResource::new()
            .set_icon("assets/icon.ico")
            // Task Manager and the file's Properties dialog show these.
            .set("FileDescription", "Path Hunter")
            .set("ProductName", "Path Hunter")
            .compile()
            .expect("failed to embed the Windows icon resource");
    }
}
