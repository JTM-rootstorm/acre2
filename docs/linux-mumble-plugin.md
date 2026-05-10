# Linux Mumble Plugin

This branch can build a native Linux Mumble plugin without configuring the Windows-only TeamSpeak, Arma, Steam helper, or DirectX targets.

## Local build

```bash
./scripts/local_linux_mumble_build.sh
```

The script configures `build/linux-mumble` with `ACRE_BUILD_MUMBLE_LINUX=ON`, `ACRE_ENABLE_DIRECTX=OFF`, and `ACRE_ENABLE_SOCKET_IPC=ON`, then builds `ACRE2Mumble`.

## Validation

```bash
./scripts/local_ci_smoke.sh
```

This builds the plugin, checks required Mumble exports with `nm` or `readelf`, and prints `ldd` linkage. The plugin should not link against Windows DLLs or Wine libraries.

## Manual install

Copy `acre2_mumble_plugin.so` from the Linux build tree into your user Mumble plugin directory, restart Mumble, and enable the plugin. Run Mumble from a terminal during first tests so loader errors and ACRE logs are visible.

The native plugin starts a loopback-only socket IPC server for Arma under WINE or Proton. Set `ACRE2_IPC_PORT` to override the default port `19141`.
