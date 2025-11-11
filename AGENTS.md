# Repository Guidelines

## Project Structure & Module Organization
- docs/ – Design and integration notes (e.g., MACsec SDK notes).
- src/ – Core libraries and driver interfaces; new drivers live in `src/drivers/`.
- wpa_supplicant/ – Client binaries, build files, and example configs.
- build/ – Build artifacts (created by make).

## Build, Test, and Development Commands
- Configure: create `wpa_supplicant/.config` (example)
  - `CONFIG_MACSEC=y`, `CONFIG_DRIVER_WIRED=y`, optional drivers like `CONFIG_DRIVER_MACSEC_DUMMY=y`.
- Build: `make -C wpa_supplicant -j$(nproc)`
  - Produces `wpa_supplicant/wpa_supplicant` and `wpa_supplicant/wpa_cli`.
- Run (example, PSK‑MKA):
  - `sudo mkdir -p /tmp/wpas`
  - `sudo ./wpa_supplicant -i eth0 -D macsec_dummy -c ./macsec-psk.conf -C /tmp/wpas -dd`
- Clean: `make -C wpa_supplicant clean`

## Coding Style & Naming Conventions
- Language: C (C99); keep code portable across Unix-like systems.
- Indentation: tabs (project default); keep lines reasonably short (~100 col).
- Naming: drivers `driver_<area>_<vendor>.c` (e.g., `driver_macsec_dummy.c`).
- Headers: include local headers with quotes, system headers first.
- Comments: concise, explain “why”; avoid noisy restatements.
- Strings/encoding: ASCII only unless required by existing code.

## Testing Guidelines
- No central unit-test harness; verify with debug logs and CLI:
  - Run with `-dd` and inspect `wpa_printf()` output.
  - Use `wpa_cli -p /tmp/wpas status` to inspect runtime state.
- Build must be warning-free with default CFLAGS; prefer adding checks with `-Wall -Wextra` locally.

## Commit & Pull Request Guidelines
- Commits: short imperative title (<=72 chars), followed by a concise body describing what/why and affected paths.
- Scope changes narrowly; one logical change per commit.
- PRs: include context, reproducer (commands/config), and before/after behavior. Link related issues and add logs if relevant.
- For new drivers: include build glue (`drivers.mk/.mak`, `drivers.c`, `driver.h` extern) and a minimal run guide in `docs/`.

## Security & Configuration Tips
- Many operations require CAP_NET_ADMIN/CAP_NET_RAW; run with root or `setcap`.
- Do not commit secrets (certs/keys). Put example configs under `docs/`.
