// Boot kacchiOS (Multiboot ELF) in the v86 x86 emulator; COM1 is wired to the xterm.js terminal,
// like `qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio`.
"use strict";
window.emulator = new V86({
  wasm_path: "vendor/v86.wasm",
  bios: { url: "vendor/seabios.bin" },
  vga_bios: { url: "vendor/vgabios.bin" },
  multiboot: { url: "kernel.elf" },
  memory_size: 64 * 1024 * 1024,
  serial_container_xtermjs: document.getElementById("term"),
  disable_keyboard: true,
  disable_mouse: true,
  disable_speaker: true,   // no audio needed; avoids an AudioWorklet
  autostart: true,
});
// A fresh page load is a clean cold boot (also recovers from the `crash` command, which halts the OS).
document.getElementById("restart").addEventListener("click", () => location.reload());
